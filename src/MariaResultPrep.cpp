#include "pch.h"

#include <algorithm>

#include "MariaResultPrep.h"
#include "DbConnection.h"
#include <mysqld_error.h>
#include "MariaResult.h"
#include "MariaAltrep.h"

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
      output_ready_(false),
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

  // If the query returns results, cache column names and types
  update_metadata(true);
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
    // The caller sets up names, types and the output binding
    // with update_metadata().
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
    // The metadata may become available only after mysql_stmt_execute()
    update_metadata(true);
  }

  bound_ = true;
}

cpp11::list MariaResultPrep::get_column_info(MariaBigint bigint) {
  using namespace cpp11::literals;
  cpp11::writable::strings names(nCols_), types(nCols_);
  for (int i = 0; i < nCols_; i++) {
    names[i] = names_[i];
    types[i] = type_name(types_[i], bigint);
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

cpp11::list MariaResultPrep::fetch(int n_max, MariaBigint bigint) {
  if (!bound_) {
    cpp11::stop("Query needs to be bound before fetching");
  }
  if (!has_result()) {
    if (names_.size() == 0) {
      cpp11::warning(
        "Use dbExecute() instead of dbGetQuery() for statements, and also "
        "avoid dbFetch()"
      );
    }
    return df_create(types_, names_, 0, bigint);
  }
  if (n_max == 0) {
    // Plain vectors without S3 classes, as before the chunk store
    return df_create(types_, names_, 0, bigint);
  }

  // The data frame holds the only references to the chunk,
  // so it is released when the last column is.
  return df_from_chunk(fetch_chunk(n_max), bigint);
}

MariaChunkPtr MariaResultPrep::fetch_chunk(int n_max) {
  if (!bound_) {
    cpp11::stop("Query needs to be bound before fetching");
  }

  // The chunk takes the column metadata as it is at fetch time,
  // as established by update_metadata() after the latest execution.
  // Rows of later parameter sets have the same types,
  // update_metadata() raises an error otherwise.
  MariaChunkPtr chunk(new MariaChunk(info_));
  if (!has_result() || n_max == 0) {
    return chunk;
  }

  // Capped, so that a large n does not allocate for rows that never come
  chunk->reserve(n_max < 0 ? 100 : std::min(n_max, 65536));

  int i = 0;
  while (n_max < 0 || i < n_max) {
    if (!step()) {
      break;
    }

    bindingOutput_.append_to(*chunk);

    ++i;
    if (i % 1024 == 0) {
      cpp11::check_user_interrupt();
    }
  }

  return chunk;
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
  info_.clear();
  nCols_ = mysql_num_fields(pSpec_);
  MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);

  for (int i = 0; i < nCols_; ++i) {
    names_.push_back(fields[i].name);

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

    MariaColumnInfo info;
    info.name = fields[i].name;
    info.field_type = fields[i].type;
    info.flags = fields[i].flags;
    info.length = fields[i].length;
    info.decimals = fields[i].decimals;
    info.charsetnr = fields[i].charsetnr;
    info.type = type;
    info_.push_back(info);
  }

  unknown_types_.assign(nCols_, false);
  for (int i = 0; i < nCols_; ++i) {
    unknown_types_[i] = nParams_ > 0 && fields[i].type == MYSQL_TYPE_NULL;
  }
}

// At prepare time, the server reports MYSQL_TYPE_NULL
// for a result column that is just a placeholder, as in `SELECT ? AS x`.
// The actual type is known only after mysql_stmt_execute() (#604),
// so the metadata of these columns is read again after each execution.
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
//
// For the first parameter set of a dbBind(),
// the column types and the output bindings follow the new metadata.
// The types of all further parameter sets must agree with the first one,
// because their rows are appended to the same data frame by fetch().
// A column that holds only NULL in a later set is fine,
// its values are read as NA.
// Any other change of a placeholder column is an error,
// rather than a silent misreading of its values.
// (Columns with a type known at prepare time are converted
// by the client library as before, without this check.)
// The error leaves the column types as they were
// and skips the remaining parameter sets,
// so that a later dbFetch() returns no rows and a new dbBind() works.
//
// If the metadata appears only after an execution,
// as for some statements without metadata at prepare time,
// the first call caches the names and types of all columns,
// treats the placeholder columns as for a first parameter set,
// and then sets up the output binding once.
// The column info for the chunks follows the types,
// and is changed only for the first parameter set,
// so that a chunk never mixes types.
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
  bool fresh = !output_ready_;
  if (fresh) {
    cache_metadata();
    output_ready_ = true;
    first_set = true;
  }
  if (std::find(unknown_types_.begin(), unknown_types_.end(), true) ==
      unknown_types_.end()) {
    if (fresh) {
      bindingOutput_.setup(pStatement_, info_);
    }
    return;
  }

  MYSQL_RES* spec = mysql_stmt_result_metadata(pStatement_);
  if (spec == NULL) {
    if (fresh) {
      bindingOutput_.setup(pStatement_, info_);
    }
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
    types[i] = variable_type_from_field_type(
      fields[i].type,
      binary,
      length1,
      is_unsigned
    );
    if (!first_set && types[i] != types_[i] && mismatch < 0) {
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

  if (first_set) {
    for (int i = 0; i < nCols_; ++i) {
      if (!unknown_types_[i]) {
        continue;
      }
      info_[i].field_type = fields[i].type;
      info_[i].flags = fields[i].flags;
      info_[i].length = fields[i].length;
      info_[i].decimals = fields[i].decimals;
      info_[i].charsetnr = fields[i].charsetnr;
      info_[i].type = types[i];
    }
  }

  if (fresh || types != types_) {
    types_ = types;
    bindingOutput_.setup(pStatement_, info_);
  }
}
