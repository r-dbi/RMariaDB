#include "pch.h"

#ifndef __RMARIADB_TYPES__
#define __RMARIADB_TYPES__

#include "DbConnection.h"
#include "DbResult.h"
#include "MariaBinding.h"

// The external pointer is cleared by connection_release(),
// so a closed connection fails with a clear error (#637).
inline DbConnectionPtr& connection_ptr(SEXP from) {
  DbConnectionPtr* connection = (DbConnectionPtr*)(R_ExternalPtrAddr(from));
  if (!connection) {
    cpp11::stop("Invalid or closed connection");
  }
  return *connection;
}

namespace cpp11 {

template <typename T>
enable_if_t<std::is_same<decay_t<T>, DbConnection*>::value, decay_t<T>> as_cpp(
  SEXP from
) {
  return connection_ptr(from).get();
}

template <typename T>
enable_if_t<std::is_same<decay_t<T>, DbResult*>::value, decay_t<T>> as_cpp(
  SEXP from
) {
  DbResult* result = (DbResult*)(R_ExternalPtrAddr(from));
  if (!result) {
    stop("Invalid result set");
  }
  return result;
}

}  // namespace cpp11

#endif
