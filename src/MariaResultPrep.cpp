#include "pch.h"

#include <algorithm>

#include "MariaResultPrep.h"
#include "DbConnection.h"
#include <mysqld_error.h>
#include "MariaResult.h"
#include "DeferredWarnings.h"
#include "MariaDataFrameSink.h"

MariaResultPrep::MariaResultPrep(
  const DbConnectionPtr& pConn,
  bool is_statement
)
    : pConn_(pConn),
      pStatement_(NULL),
      pSpec_(NULL),
      rowsAffected_(0),
      rowsFetched_(0),
      nCols_(0),
      nParams_(0),
      bound_(false),
      complete_(false),
      is_statement_(is_statement) {
  pStatement_ = mysql_stmt_init(pConn_->get_conn());
  if (pStatement_ == NULL) {
    cpp11::stop("Out of memory");
  }
}

MariaResultPrep::~MariaResultPrep() {
  MariaResultPrep::close();
}

void MariaResultPrep::send_query(const std::string& sql) {
  sql_ = sql;
  if (mysql_stmt_prepare(pStatement_, sql_.data(), sql_.size()) != 0) {
    if (mysql_stmt_errno(pStatement_) == ER_UNSUPPORTED_PS) {
      throw UnsupportedPS();
    }

    throw_error();
  }

  nParams_ = static_cast<int>(mysql_stmt_param_count(pStatement_));

  // Need to set pSpec_ before calling execute()
  pSpec_ = mysql_stmt_result_metadata(pStatement_);

  if (nParams_ == 0) {
    // Not parameterised so we can execute immediately
    execute();
    bound_ = true;
  }

  if (has_result()) {
    // Query returns results, so cache column names and types
    cache_metadata();
    bindingOutput_.setup(pStatement_, types_);

    unknown_types_.assign(nCols_, false);
    MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);
    for (int i = 0; i < nCols_; ++i) {
      unknown_types_[i] = nParams_ > 0 && fields[i].type == MYSQL_TYPE_NULL;
    }
    prepare_types_ = types_;
    prepare_typed_.assign(nCols_, false);
    null_only_types_.assign(nCols_, -1);
  }
}

void MariaResultPrep::close() {
  if (has_result()) {
    mysql_free_result(pSpec_);
    pSpec_ = NULL;
  }

  if (pStatement_ != NULL) {
    mysql_stmt_close(pStatement_);
    pStatement_ = NULL;
  }

  pConn_->autocommit();
}

void MariaResultPrep::execute() {
  complete_ = false;

  if (mysql_stmt_execute(pStatement_) != 0) {
    throw_error();
  }
  if (!has_result() && !is_statement_) {
    // try again after mysql_stmt_execute, in case pSpec_ == NULL
    pSpec_ = mysql_stmt_result_metadata(pStatement_);
  }
  if (!has_result()) {
    rowsAffected_ += mysql_stmt_affected_rows(pStatement_);
  }
}

void MariaResultPrep::bind(const cpp11::list& params) {
  // Unbound until the execution below succeeds,
  // so that a failed rebind does not leave the result out of sync (#614).
  bound_ = false;
  rowsAffected_ = 0;
  rowsFetched_ = 0;

  bindingInput_.setup(pStatement_);
  bindingInput_.init_binding(params);

  if (has_result() && bindingInput_.type_changed()) {
    reprepare();
  }

  if (has_result()) {
    // Execute the first row of parameters now,
    // so that dbHasCompleted() is FALSE until the results are fetched.
    // step() executes the remaining rows.
    // Only after the execution does the server report
    // the actual types of the result columns (#604).
    if (bindingInput_.bind_next_row()) {
      execute();
      update_metadata(true);
    } else {
      complete_ = true;
    }
  } else {
    while (bindingInput_.bind_next_row()) {
      execute();
    }
  }

  bound_ = true;
}

// A MySQL server keeps the result types of a statement
// from its first execution with non-NULL parameters,
// and converts the values of later executions to them,
// so that 'abc' after 1.5 comes back as 0 (#638).
// A statement prepared again types its results afresh.
// It is prepared in a new handle,
// so that a failure leaves the current statement as it was.
void MariaResultPrep::reprepare() {
  // Rows of the previous binding that were not fetched
  // keep the connection busy
  mysql_stmt_free_result(pStatement_);

  MYSQL_STMT* statement = mysql_stmt_init(pConn_->get_conn());
  if (statement == NULL) {
    cpp11::stop("Out of memory");
  }
  if (mysql_stmt_prepare(statement, sql_.data(), sql_.size()) != 0) {
    std::string error = mysql_stmt_error(statement);
    unsigned int errno_ = mysql_stmt_errno(statement);
    mysql_stmt_close(statement);
    cpp11::stop("%s [%i]", error.c_str(), errno_);
  }
  MYSQL_RES* spec = mysql_stmt_result_metadata(statement);
  if (spec == NULL ||
      static_cast<int>(mysql_num_fields(spec)) != nCols_) {
    if (spec != NULL) {
      mysql_free_result(spec);
    }
    mysql_stmt_close(statement);
    cpp11::stop("The number of result columns has changed after binding.");
  }

  mysql_free_result(pSpec_);
  mysql_stmt_close(pStatement_);
  pStatement_ = statement;
  pSpec_ = spec;
  bindingInput_.setup(pStatement_);
  set_prepare_types();
}

void MariaResultPrep::set_prepare_types() {
  MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);
  for (int i = 0; i < nCols_; ++i) {
    bool binary = fields[i].charsetnr == 63;
    bool length1 = fields[i].length == 1;
    bool is_unsigned = (fields[i].flags & UNSIGNED_FLAG) != 0;
    prepare_types_[i] = variable_type_from_field_type(
      fields[i].type,
      binary,
      length1,
      is_unsigned
    );
  }
}

cpp11::list MariaResultPrep::get_column_info() {
  using namespace cpp11::literals;
  cpp11::writable::strings names(nCols_), types(nCols_);
  for (int i = 0; i < nCols_; i++) {
    names[i] = names_[i];
    types[i] = type_name(types_[i]);
  }

  return cpp11::writable::list({ "name"_nm = names, "type"_nm = types });
}

bool MariaResultPrep::has_result() const {
  return pSpec_ != NULL;
}

bool MariaResultPrep::step() {
  while (!fetch_row()) {
    if (!bindingInput_.bind_next_row()) {
      return false;
    }
    execute();
    update_metadata(false);
  }

  for (int i = 0; i < nCols_; ++i) {
    if (null_only_types_[i] >= 0 && !bindingOutput_.is_null(i)) {
      type_mismatch(i, static_cast<MariaFieldType>(null_only_types_[i]));
    }
  }

  rowsFetched_++;

  return true;
}

bool MariaResultPrep::fetch_row() {
  if (complete_) {
    return false;
  }

  int result = mysql_stmt_fetch(pStatement_);

  switch (result) {
  // We expect truncation whenever there's a string or blob
  case MYSQL_DATA_TRUNCATED:
  case 0:
    return true;
  case 1:
    throw_error();
  case MYSQL_NO_DATA:
    complete_ = true;
    return false;
  }
  return false;
}

cpp11::list MariaResultPrep::fetch(int n_max) {
  MariaDataFrameSink sink(n_max);
  fetch_into(sink);
  return sink.get_data();
}

void MariaResultPrep::fetch_into(MariaRowSink& sink) {
  if (!bound_) {
    cpp11::stop("Query needs to be bound before fetching");
  }
  if (!has_result() && names_.size() == 0) {
    defer_warning(
      "Use dbExecute() instead of dbGetQuery() for statements, and also "
      "avoid dbFetch()"
    );
  }

  // bind() has run update_metadata() for the first parameter set,
  // see MariaRowSink::begin()
  sink.begin(names_, types_, fields_);
  if (!has_result()) {
    return;
  }

  int i = 0;
  while (sink.remaining() != 0 && step()) {
    sink.append(bindingOutput_);

    ++i;
    if (i % 1024 == 0) {
      cpp11::check_user_interrupt();
      // An interrupt handler that resumes can run a query or dbDisconnect(),
      // which closes this result (#621)
      check_open();
    }
  }
}

int MariaResultPrep::n_rows_affected() {
  if (!bound_) {
    return NA_INTEGER;
  }
  // FIXME: > 2^32 rows?
  return static_cast<int>(rowsAffected_);
}

int MariaResultPrep::n_rows_fetched() {
  if (!bound_) {
    return 0;
  }
  // FIXME: > 2^32 rows?
  return static_cast<int>(rowsFetched_);
}

bool MariaResultPrep::complete() const {
  if (!bound_) {
    return FALSE;
  }
  return !has_result() ||  // query doesn't have results
         complete_;        // we've fetched all available results
}

void MariaResultPrep::check_open() const {
  // close() has freed the statement, only the members of this object remain
  if (pStatement_ == NULL || !pConn_->is_valid()) {
    cpp11::stop("The result was closed while it was being fetched.");
  }
}

void MariaResultPrep::throw_error() {
  // MariaDB Connector/C leaves the statement's error empty
  // when the server fails during a fetch.
  // The connection holds it then (#603).
  if (mysql_stmt_errno(pStatement_) == 0) {
    // The connection is NULL after it was closed.
    MYSQL* conn = pConn_->get_conn();
    if (conn != NULL && mysql_errno(conn) != 0) {
      cpp11::stop("%s [%i]", mysql_error(conn), mysql_errno(conn));
    }
    cpp11::stop("Unknown error");
  }

  cpp11::stop(
    "%s [%i]",
    mysql_stmt_error(pStatement_),
    mysql_stmt_errno(pStatement_)
  );
}

static MariaFieldInfo field_info(const MYSQL_FIELD& field) {
  MariaFieldInfo info;
  info.type = field.type;
  info.flags = field.flags;
  info.length = field.length;
  info.decimals = field.decimals;
  info.charsetnr = field.charsetnr;
  return info;
}

void MariaResultPrep::cache_metadata() {
  names_.clear();
  types_.clear();
  fields_.clear();
  nCols_ = mysql_num_fields(pSpec_);
  MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);

  for (int i = 0; i < nCols_; ++i) {
    names_.push_back(fields[i].name);
    fields_.push_back(field_info(fields[i]));

    bool binary = fields[i].charsetnr == 63;
    bool length1 = fields[i].length == 1;
    bool is_unsigned = (fields[i].flags & UNSIGNED_FLAG) != 0;
    MariaFieldType type = variable_type_from_field_type(
      fields[i].type,
      binary,
      length1,
      is_unsigned
    );
    types_.push_back(type);
  }
}

// Only after mysql_stmt_execute() does the server report
// the actual types of the result columns,
// so the metadata is read again after each execution (#604).
// At prepare time, a MariaDB server reports MYSQL_TYPE_NULL
// for a result column that is just a placeholder, as in `SELECT ? AS x`,
// and a MySQL server a string type.
// A DOUBLE value read through a string binding comes back as "" or "0",
// because the client libraries shorten the number
// to the empty buffer of the binding (#638).
//
// With some servers, a NULL parameter gives a column of type NULL
// or a zero-length binary string, whatever the type of the R vector.
// If such a column is NULL at prepare time
// and the first parameter set has a NULL character or blob parameter,
// it is read as character,
// so that NA in the first row of a character parameter
// keeps the column a string.
// Otherwise, as for `SELECT NULL` or an NA integer parameter,
// the column is read as integer, the type of an all-NULL column.
//
// For the first parameter set of a dbBind(),
// the column types and the output bindings follow the new metadata.
// The types of all further parameter sets must agree with the first one,
// because their rows are appended to the same data frame by fetch().
// A column that holds only NULL in a later set is fine,
// its values are read as NA.
//
// A NULL parameter can change the type of an expression over it,
// as for `SELECT ? + 1` with an integer parameter,
// which is BIGINT for a value but INT for NULL with a MariaDB server.
// If the first set has a NULL parameter,
// a column with a type at prepare time keeps that type,
// as `? + 1` keeps DOUBLE,
// and a later set may change it to a type
// that the client library converts without loss,
// such as an integer to DOUBLE or a string to a blob.
// In a later set with a NULL parameter,
// a column of another type is fine as long as its values are NULL.
// (A MySQL server reports the prepare-time type
// for a column that is just a placeholder and NULL in the first set,
// so that such a column stays a string.)
// Any other change of a column type is an error,
// rather than a silent misreading of its values.
// The error leaves the column types as they were
// and skips the remaining parameter sets,
// so that a later dbFetch() returns no rows and a new dbBind() works.
// Whether the client library reads a value of type `from`
// into a binding of type `to` without loss
static bool converts_without_loss(MariaFieldType from, MariaFieldType to) {
  switch (to) {
  case MY_DBL:
    return from == MY_INT32 || from == MY_INT64 || from == MY_LGL;
  case MY_INT64:
    return from == MY_INT32 || from == MY_LGL;
  case MY_RAW:
    return from == MY_STR;
  default:
    return false;
  }
}

static bool is_null_column(const MYSQL_FIELD& field) {
  if (field.type == MYSQL_TYPE_NULL) {
    return true;
  }
  bool string =
    field.type == MYSQL_TYPE_STRING || field.type == MYSQL_TYPE_VAR_STRING;
  return string && field.charsetnr == 63 && field.length == 0;
}

void MariaResultPrep::update_metadata(bool first_set) {
  if (!has_result()) {
    return;
  }

  MYSQL_RES* spec = mysql_stmt_result_metadata(pStatement_);
  if (spec == NULL) {
    return;
  }
  if (static_cast<int>(mysql_num_fields(spec)) != nCols_) {
    mysql_free_result(spec);
    cpp11::stop("The number of result columns has changed after binding.");
  }

  // Copy the fields and free the metadata before computing the types,
  // so that an error (or a warning turned error) cannot leak it.
  // Only the numeric members of the copies are used,
  // their string members point into the freed metadata.
  MYSQL_FIELD* spec_fields = mysql_fetch_fields(spec);
  std::vector<MYSQL_FIELD> fields(spec_fields, spec_fields + nCols_);
  mysql_free_result(spec);

  std::vector<MariaFieldType> types = types_;
  bool null_param = bindingInput_.has_null();
  bool null_string_param = bindingInput_.has_null_string();
  int mismatch = -1;
  std::fill(null_only_types_.begin(), null_only_types_.end(), -1);

  for (int i = 0; i < nCols_; ++i) {
    if (first_set) {
      fields_[i] = field_info(fields[i]);
      prepare_typed_[i] = false;
    }
    if (unknown_types_[i] && is_null_column(fields[i])) {
      if (first_set) {
        types[i] = null_string_param ? MY_STR
                                     : variable_type_from_field_type(
                                         MYSQL_TYPE_NULL,
                                         false,
                                         false,
                                         false
                                       );
      }
      continue;
    }

    bool binary = fields[i].charsetnr == 63;
    bool length1 = fields[i].length == 1;
    bool is_unsigned = (fields[i].flags & UNSIGNED_FLAG) != 0;
    MariaFieldType type = variable_type_from_field_type(
      fields[i].type,
      binary,
      length1,
      is_unsigned
    );
    if (first_set) {
      if (null_param && !unknown_types_[i]) {
        types[i] = prepare_types_[i];
        prepare_typed_[i] = true;
      } else {
        types[i] = type;
      }
      continue;
    }
    if (type == types_[i]) {
      continue;
    }
    if (prepare_typed_[i] && converts_without_loss(type, types_[i])) {
      continue;
    }
    if (null_param) {
      null_only_types_[i] = type;
      continue;
    }
    if (mismatch < 0) {
      types[i] = type;
      mismatch = i;
    }
  }

  if (mismatch >= 0) {
    type_mismatch(mismatch, types[mismatch]);
  }

  // Always for the first set, reprepare() drops the output bindings
  if (first_set) {
    types_ = types;
    bindingOutput_.setup(pStatement_, types_);
  }
}

// The error leaves the column types as they were
// and skips the remaining parameter sets,
// so that no row is misread by a later dbFetch()
void MariaResultPrep::type_mismatch(int i, MariaFieldType type) {
  complete_ = true;
  std::fill(null_only_types_.begin(), null_only_types_.end(), -1);
  while (bindingInput_.bind_next_row()) {}
  cpp11::stop(
    "Column `%s` has type %s for this set of parameters, but %s for the "
    "first one. "
    "Bind parameters of the same types, or use a CAST() in the query.",
    names_[i].c_str(),
    type_name(type).c_str(),
    type_name(types_[i]).c_str()
  );
}
