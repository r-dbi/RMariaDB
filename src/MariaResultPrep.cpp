#include "pch.h"

#include "MariaResultPrep.h"
#include "DbConnection.h"
#include <mysqld_error.h>
#include "MariaResult.h"
#include "MariaAltrep.h"

#include <algorithm>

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

  setup_output();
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
    // Before the chunk store, names, types and the output binding
    // were never set up in this case.
    setup_output();
  }
  if (!has_result()) {
    rowsAffected_ += mysql_stmt_affected_rows(pStatement_);
  }
}

void MariaResultPrep::bind(const cpp11::list& params) {
  rowsAffected_ = 0;

  bindingInput_.setup(pStatement_);
  bindingInput_.init_binding(params);

  if (has_result()) {
    complete_ = true;
  } else {
    while (bindingInput_.bind_next_row()) {
      execute();
    }
  }

  bound_ = true;
}

cpp11::list MariaResultPrep::get_column_info() {
  using namespace cpp11::literals;
  setup_output();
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
  setup_output();
  if (!has_result()) {
    if (names_.size() == 0) {
      cpp11::warning(
        "Use dbExecute() instead of dbGetQuery() for statements, and also "
        "avoid dbFetch()"
      );
    }
    return df_create(types_, names_, 0);
  }
  if (n_max == 0) {
    // Plain vectors without S3 classes, as before the chunk store
    return df_create(types_, names_, 0);
  }

  // The data frame holds the only references to the chunk,
  // so it is released when the last column is.
  return df_from_chunk(fetch_chunk(n_max));
}

MariaChunkPtr MariaResultPrep::fetch_chunk(int n_max) {
  if (!bound_) {
    cpp11::stop("Query needs to be bound before fetching");
  }

  setup_output();

  // The chunk takes the column metadata as it is at fetch time.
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
  cpp11::stop(
    "%s [%i]",
    mysql_stmt_error(pStatement_),
    mysql_stmt_errno(pStatement_)
  );
}

void MariaResultPrep::setup_output() {
  // The metadata may become available only after mysql_stmt_execute().
  if (!has_result() || output_ready_) {
    return;
  }

  // Query returns results, so cache column names and types
  cache_metadata();
  bindingOutput_.setup(pStatement_, types_);
  output_ready_ = true;
}

void MariaResultPrep::cache_metadata() {
  nCols_ = mysql_num_fields(pSpec_);
  MYSQL_FIELD* fields = mysql_fetch_fields(pSpec_);

  for (int i = 0; i < nCols_; ++i) {
    names_.push_back(fields[i].name);

    bool binary = fields[i].charsetnr == 63;
    bool length1 = fields[i].length == 1;
    MariaFieldType type =
      variable_type_from_field_type(fields[i].type, binary, length1);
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
}
