#include "pch.h"

#include <algorithm>
#include <cctype>

#include "MariaResultPrep.h"
#include "DbConnection.h"
#include <mysqld_error.h>
#include "MariaResult.h"
#include "DeferredWarnings.h"

// MariaDB 10 and later report a version of 100000 or more, MySQL stays below.
// The version string alone can be rewritten, for instance by a proxy.
static bool is_mariadb_server(MYSQL* conn) {
  if (mysql_get_server_version(conn) >= 100000) {
    return true;
  }
  std::string info(mysql_get_server_info(conn));
  std::transform(info.begin(), info.end(), info.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return info.find("mariadb") != std::string::npos;
}

static bool is_string_field(const MYSQL_FIELD& field) {
  return field.type == MYSQL_TYPE_STRING ||
         field.type == MYSQL_TYPE_VAR_STRING ||
         field.type == MYSQL_TYPE_VARCHAR;
}

// A column of a real table has an origin table, an expression or a placeholder
// has none.
static bool is_table_column(const MYSQL_FIELD& field) {
  return field.org_table != NULL && field.org_table[0] != '\0';
}

// See update_metadata()
static bool is_unknown_type(const MYSQL_FIELD& field, bool mysql_server) {
  if (field.type == MYSQL_TYPE_NULL) {
    return true;
  }
  return mysql_server && is_string_field(field) && field.charsetnr != 63 &&
         !is_table_column(field);
}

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
      is_statement_(is_statement),
      mysql_server_(false),
      first_set_(false) {
  pStatement_ = mysql_stmt_init(pConn_->get_conn());
  if (pStatement_ == NULL) {
    cpp11::stop("Out of memory");
  }
}

MariaResultPrep::~MariaResultPrep() {
  MariaResultPrep::close();
}

void MariaResultPrep::send_query(const std::string& sql) {
  if (mysql_stmt_prepare(pStatement_, sql.data(), sql.size()) != 0) {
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
    if (nParams_ > 0) {
      mysql_server_ = !is_mariadb_server(pConn_->get_conn());
      MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);
      for (int i = 0; i < nCols_; ++i) {
        unknown_types_[i] = is_unknown_type(fields[i], mysql_server_);
      }
    }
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
  first_set_ = true;
  first_set_null_.assign(nCols_, true);

  bindingInput_.setup(pStatement_);
  bindingInput_.init_binding(params);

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
    first_set_ = false;
    execute();
    update_metadata(false);
  }

  if (first_set_) {
    for (int j = 0; j < nCols_; ++j) {
      if (first_set_null_[j] && !bindingOutput_.is_null(j)) {
        first_set_null_[j] = false;
      }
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
  if (!bound_) {
    cpp11::stop("Query needs to be bound before fetching");
  }
  if (!has_result()) {
    if (names_.size() == 0) {
      defer_warning(
        "Use dbExecute() instead of dbGetQuery() for statements, and also "
        "avoid dbFetch()"
      );
    }
    return df_create(types_, names_, 0);
  }

  int n = (n_max < 0) ? 100 : n_max;
  auto out = df_create(types_, names_, n);
  if (n == 0) {
    return out;
  }

  int i = 0;

  for (;;) {
    if (i >= n && n_max > 0) {
      break;
    }

    if (!step()) {
      break;
    }

    if (i >= n) {
      n *= 2;
      out = df_resize(out, n);
    }

    for (int j = 0; j < nCols_; ++j) {
      // Rcout << i << "," << j << "\n";
      bindingOutput_.set_list_value(out[j], i, j);
    }

    ++i;
    if (i % 1024 == 0) {
      cpp11::check_user_interrupt();
      // An interrupt handler that resumes can run a query or dbDisconnect(),
      // which closes this result (#621)
      check_open();
    }
  }

  // Trim back to what we actually used
  if (i < n) {
    out = df_resize(out, i);
  }
  // Set up S3 classes
  df_s3(out, types_);

  return out;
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

void MariaResultPrep::cache_metadata() {
  names_.clear();
  types_.clear();
  nCols_ = mysql_num_fields(pSpec_);
  MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);

  for (int i = 0; i < nCols_; ++i) {
    names_.push_back(fields[i].name);

    bool binary = fields[i].charsetnr == 63;
    bool length1 = fields[i].length == 1;
    MariaFieldType type =
      variable_type_from_field_type(fields[i].type, binary, length1);
    types_.push_back(type);
  }
}

// At prepare time, a MariaDB server reports MYSQL_TYPE_NULL
// for a result column that is just a placeholder, as in `SELECT ? AS x`.
// A MySQL server reports a non-binary string type instead.
// The actual type is known only after mysql_stmt_execute() (#604),
// so the metadata of these columns is read again after each execution.
// With MySQL, these are all non-binary string columns.
// One that still has a string type after the execution stays a string.
// All other columns keep the type reported at prepare time,
// even if an execution reports a different one,
// as for `SELECT ? + 1` with an integer parameter.
//
// With some servers, a NULL parameter gives a column of type NULL
// or a zero-length binary string, whatever the type of the R vector.
// If the first parameter set has a NULL character or blob parameter,
// such a column is read as character,
// so that NA in the first row of a character parameter
// keeps the column a string.
// Otherwise, as for `SELECT NULL` or an NA integer parameter,
// the column is read as integer, the type of an all-NULL column.
// With MySQL, a NULL parameter keeps the type of the previous execution,
// so a column that is NULL in the first parameter set stays a string.
// MySQL also gives a BIGINT column for an integer parameter (#638).
//
// For the first parameter set of a dbBind(),
// the column types and the output bindings follow the new metadata.
// The types of all further parameter sets must agree with the first one,
// because their rows are appended to the same data frame by fetch().
// A column that holds only NULL in a later set is fine,
// its values are read as NA.
// With MySQL, a string column whose rows in the first set are all NULL
// got its type only from a NULL parameter.
// It stays a string when a later set reports another type,
// the client library converts those values to strings.
// A later binary type is still an error:
// its bytes are not text and cannot be read as a string.
// Any other change of a placeholder column is an error,
// rather than a silent misreading of its values.
// (Columns with a type known at prepare time are converted
// by the client library as before, without this check.)
// The error leaves the column types as they were
// and skips the remaining parameter sets,
// so that a later dbFetch() returns no rows and a new dbBind() works.
static bool is_null_column(const MYSQL_FIELD& field) {
  if (field.type == MYSQL_TYPE_NULL) {
    return true;
  }
  return is_string_field(field) && field.charsetnr == 63 && field.length == 0;
}

void MariaResultPrep::update_metadata(bool first_set) {
  if (!has_result()) {
    return;
  }
  if (std::find(unknown_types_.begin(), unknown_types_.end(), true) ==
      unknown_types_.end()) {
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
  // Only the type, charset and length of the copies are used,
  // their string members point into the freed metadata.
  MYSQL_FIELD* spec_fields = mysql_fetch_fields(spec);
  std::vector<MYSQL_FIELD> fields(spec_fields, spec_fields + nCols_);
  mysql_free_result(spec);

  std::vector<MariaFieldType> types = types_;
  bool null_string_param = bindingInput_.has_null_string();
  int mismatch = -1;

  for (int i = 0; i < nCols_; ++i) {
    if (!unknown_types_[i]) {
      continue;
    }
    if (is_null_column(fields[i])) {
      if (first_set) {
        types[i] =
          null_string_param
            ? MY_STR
            : variable_type_from_field_type(MYSQL_TYPE_NULL, false, false);
      }
      continue;
    }

    bool binary = fields[i].charsetnr == 63;
    bool length1 = fields[i].length == 1;
    types[i] = variable_type_from_field_type(fields[i].type, binary, length1);
    if (first_set || types[i] == types_[i]) {
      continue;
    }
    if (mysql_server_ && types_[i] == MY_STR && first_set_null_[i] &&
        types[i] != MY_RAW) {
      types[i] = MY_STR;
    } else if (mismatch < 0) {
      mismatch = i;
    }
  }

  if (mismatch >= 0) {
    // Skip the remaining parameter sets,
    // so that no row is misread by a later dbFetch()
    complete_ = true;
    while (bindingInput_.bind_next_row()) {}
    cpp11::stop(
      "Column `%s` has type %s for this set of parameters, but %s for the "
      "first one. "
      "Bind parameters of the same types, or use a CAST() in the query.",
      names_[mismatch].c_str(),
      type_name(types[mismatch]).c_str(),
      type_name(types_[mismatch]).c_str()
    );
  }

  if (types != types_) {
    types_ = types;
    bindingOutput_.setup(pStatement_, types_);
  }
}
