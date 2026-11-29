# Connection arguments for a TLS-enabled test server, or skip.
# The TLS tests run only if RMARIADB_TLS_TEST_HOST is set.
# The server must have require_secure_transport = ON
# and a certificate signed by the CA in the file RMARIADB_TLS_TEST_CA,
# which the system does not trust.
# The certificate must be valid for the host name in RMARIADB_TLS_TEST_HOST.
# RMARIADB_TLS_TEST_PORT, RMARIADB_TLS_TEST_USER, and RMARIADB_TLS_TEST_PASSWORD
# are optional.
tls_test_args <- function() {
  host <- Sys.getenv("RMARIADB_TLS_TEST_HOST")
  if (host == "") {
    testthat::skip("Set RMARIADB_TLS_TEST_HOST to run TLS tests")
  }
  env_or_null <- function(name) {
    value <- Sys.getenv(name)
    if (value == "") NULL else value
  }
  list(
    host = host,
    port = as.integer(Sys.getenv("RMARIADB_TLS_TEST_PORT", "3306")),
    username = env_or_null("RMARIADB_TLS_TEST_USER"),
    password = env_or_null("RMARIADB_TLS_TEST_PASSWORD")
  )
}

tls_test_ca <- function() {
  ca <- Sys.getenv("RMARIADB_TLS_TEST_CA")
  if (ca == "") {
    testthat::skip("Set RMARIADB_TLS_TEST_CA to run TLS verification tests")
  }
  ca
}

tls_connect <- function(...) {
  do.call(dbConnect, c(list(MariaDB()), tls_test_args(), list(...)))
}

tls_cipher <- function(con) {
  dbGetQuery(con, "SHOW STATUS LIKE 'Ssl_cipher'")$Value
}

# MariaDB Connector/C reports its own version, 3.x,
# the MySQL client library reports 8.0 or later.
is_mariadb_connector_c <- function() {
  dbGetInfo(MariaDB())$client.version < package_version("5.0")
}
