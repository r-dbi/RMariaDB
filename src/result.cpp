#include "pch.h"
#include "RMariaDB_types.h"
#include "MariaResult.h"
#include "DeferredWarnings.h"

[[cpp11::register]]
cpp11::external_pointer<DbResult> result_create(
  cpp11::external_pointer<DbConnectionPtr> con,
  std::string sql,
  bool is_statement = false,
  bool immediate = false
) {
  raise_pending_warnings();
  clear_deferred_warnings();

  connection_ptr(con)->check_connection();
  if (connection_ptr(con)->has_query()) {
    // Before any C++ work: a calling handler may clear the previous result
    // or close the connection, both are checked again below.
    cpp11::warning("Cancelling previous query");
    connection_ptr(con)->check_connection();
  }

  const DbConnectionPtr& conn = connection_ptr(con);
  DbResult* res =
    MariaResult::create_and_send_query(conn, sql, is_statement, immediate);
  cpp11::external_pointer<DbResult> out(res, true);
  try {
    raise_deferred_warnings();
  } catch (...) {
    // A warning turned into an error (warn = 2, an exiting handler):
    // the caller never sees the result, release it now
    // so that it does not stay the connection's current result.
    out.reset();
    throw;
  }
  return out;
}

// TODO: figure out what is release in RSQLite
[[cpp11::register]]
void result_release(cpp11::external_pointer<DbResult> res) {
  clear_deferred_warnings();
  res.reset();
  raise_deferred_warnings();
}

[[cpp11::register]]
bool result_valid(cpp11::external_pointer<DbResult> res_) {
  DbResult* res = res_.get();
  return res != NULL && res->is_active();
}

[[cpp11::register]]
cpp11::list result_fetch(DbResult* res, const int n) {
  raise_pending_warnings();
  clear_deferred_warnings();
  cpp11::list out = res->fetch(n);
  raise_deferred_warnings();
  return out;
}

[[cpp11::register]]
void result_bind(DbResult* res, cpp11::list params) {
  raise_pending_warnings();
  clear_deferred_warnings();
  res->bind(params);
  raise_deferred_warnings();
}

[[cpp11::register]]
bool result_has_completed(DbResult* res) {
  return res->complete();
}

[[cpp11::register]]
int result_rows_fetched(DbResult* res) {
  return res->n_rows_fetched();
}

[[cpp11::register]]
int result_rows_affected(DbResult* res) {
  return res->n_rows_affected();
}

[[cpp11::register]]
cpp11::list result_column_info(DbResult* res) {
  return res->get_column_info();
}
