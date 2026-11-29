#include "pch.h"
#include "DbResult.h"
#include "DbConnection.h"
#include "DbResultImpl.h"

// Construction ////////////////////////////////////////////////////////////////

DbResult::DbResult(const DbConnectionPtr& pConn) : pConn_(pConn) {
  pConn_->check_connection();

  // subclass constructor can throw, the destructor will remove the
  // current result set
  pConn_->set_current_result(this);
}

DbResult::~DbResult() {
  try {
    if (is_active()) {
      pConn_->reset_current_result(this);
    }
  } catch (...) {}
}

// Publics /////////////////////////////////////////////////////////////////////

bool DbResult::complete() const {
  check_connection();
  return (impl == NULL) || impl->complete();
}

bool DbResult::is_active() const {
  return pConn_->is_current_result(this);
}

int DbResult::n_rows_fetched() {
  check_connection();
  return impl->n_rows_fetched();
}

int DbResult::n_rows_affected() {
  check_connection();
  return impl->n_rows_affected();
}

void DbResult::bind(const cpp11::list& params) {
  check_connection();
  if (!is_active()) {
    cpp11::stop("Inactive result set");
  }

  validate_params(params);
  impl->bind(params);
}

cpp11::list DbResult::fetch(const int n_max, MariaBigint bigint) {
  check_connection();
  if (!is_active()) {
    cpp11::stop("Inactive result set");
  }

  return impl->fetch(n_max, bigint);
}

cpp11::list DbResult::get_column_info(MariaBigint bigint) {
  // Memory leak if cpp11::writable::list is returned?
  // https://github.com/r-dbi/RMariaDB/issues/309
  check_connection();
  cpp11::writable::list out = impl->get_column_info(bigint);

  out.attr("row.names") =
    cpp11::integers({ NA_INTEGER, static_cast<int>(-Rf_length(out[0])) });
  out.attr("class") = "data.frame";

  return out;
}

void DbResult::close() {
  // Called from destructor
  if (impl) {
    impl->close();
  }
}

// Privates ///////////////////////////////////////////////////////////////////

void DbResult::check_connection() const {
  // DbConnection::disconnect() has closed this result already,
  // its state must not be used any more.
  if (!pConn_->is_valid()) {
    cpp11::stop("The connection of this result has been closed.");
  }
}

void DbResult::validate_params(const cpp11::list& params) const {
  if (params.size() != 0) {
    auto first_col = params[0];
    auto n = Rf_length(first_col);

    for (int j = 1; j < params.size(); ++j) {
      auto col = params[j];
      if (Rf_length(col) != n) {
        cpp11::stop("Parameter %i does not have length %d.", j + 1, n);
      }
    }
  }
}
