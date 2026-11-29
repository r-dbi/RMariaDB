#include <cpp11.hpp>
#include <mysql.h>

#include <vector>

// MariaDB Connector/C reports MYSQL_VERSION_ID >= 100000,
// and MySQL >= 26 does too since it moved to calendar versioning.
// Tell them apart by the macros that only MariaDB's headers define.
#if defined(LIBMARIADB) || defined(MARIADB_PACKAGE_VERSION_ID) || \
  defined(MARIADB_BASE_VERSION)
#define RMARIADB_MARIADB_CLIENT 1
#else
#define RMARIADB_MARIADB_CLIENT 0
#endif

#if !RMARIADB_MARIADB_CLIENT && MYSQL_VERSION_ID >= 80000
#define RMARIADB_MYSQL_8_OR_LATER 1
#else
#define RMARIADB_MYSQL_8_OR_LATER 0
#endif

// MariaDB Connector/C 3.x controls TLS with MYSQL_OPT_SSL_ENFORCE
// and MYSQL_OPT_SSL_VERIFY_SERVER_CERT.
// Only Connector/C defines MARIADB_PACKAGE_VERSION_ID,
// the client libraries of MariaDB server 10.0 and 10.1 do not.
#if defined(MARIADB_PACKAGE_VERSION_ID) && MARIADB_PACKAGE_VERSION_ID >= 30000
#define RMARIADB_HAVE_SSL_ENFORCE 1
#else
#define RMARIADB_HAVE_SSL_ENFORCE 0
#endif

#if RMARIADB_MYSQL_8_OR_LATER
#define my_bool bool
#endif
