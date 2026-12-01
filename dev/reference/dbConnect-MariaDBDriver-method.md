# Connect/disconnect to a MariaDB DBMS

These methods are straight-forward implementations of the corresponding
generic functions.

## Usage

``` r
MariaDB()

# S4 method for class 'MariaDBDriver'
dbConnect(
  drv,
  dbname = NULL,
  username = NULL,
  password = NULL,
  host = NULL,
  unix.socket = NULL,
  port = 0,
  client.flag = 0,
  group = "rs-dbi",
  default.file = NULL,
  ssl.key = NULL,
  ssl.cert = NULL,
  ssl.ca = NULL,
  ssl.capath = NULL,
  ssl.cipher = NULL,
  ssl.mode = NULL,
  ...,
  groups = NULL,
  load_data_local_infile = FALSE,
  bigint = c("integer64", "integer", "numeric", "character"),
  timeout = 10,
  timezone = "+00:00",
  timezone_out = NULL,
  reconnect = FALSE,
  mysql = NULL
)
```

## Arguments

- drv:

  an object of class
  [MariaDBDriver](https://rmariadb.r-dbi.org/dev/reference/MariaDBDriver-class.md)
  or
  [MariaDBConnection](https://rmariadb.r-dbi.org/dev/reference/MariaDBConnection-class.md).

- dbname:

  string with the database name or NULL. If not NULL, the connection
  sets the default database to this value.

- username, password:

  Username and password. If username omitted, defaults to the current
  user. If password is omitted, only users without a password can log
  in.

- host:

  string identifying the host machine running the MariaDB server or
  NULL. If NULL or the string `"localhost"`, a connection to the local
  host is assumed.

- unix.socket:

  (optional) string of the unix socket or named pipe.

- port:

  (optional) integer of the TCP/IP default port.

- client.flag:

  (optional) integer setting various MariaDB client flags, see
  [Client-flags](https://rmariadb.r-dbi.org/dev/reference/Client-flags.md)
  for details.

- group:

  string identifying a section in the `default.file` to use for setting
  authentication parameters (see `MariaDB()`).

- default.file:

  string of the filename with MariaDB client options, only relevant if
  `groups` is given. The default value depends on the operating system
  (see references), on Linux and OS X the files `~/.my.cnf` and
  `~/.mylogin.cnf` are used. Expanded with
  [`normalizePath()`](https://rdrr.io/r/base/normalizePath.html).

- ssl.key:

  (optional) string of the filename of the SSL key file to use. Expanded
  with [`normalizePath()`](https://rdrr.io/r/base/normalizePath.html).

- ssl.cert:

  (optional) string of the filename of the SSL certificate to use.
  Expanded with
  [`normalizePath()`](https://rdrr.io/r/base/normalizePath.html).

- ssl.ca:

  (optional) string of the filename of an SSL certificate authority file
  to use. Expanded with
  [`normalizePath()`](https://rdrr.io/r/base/normalizePath.html).

- ssl.capath:

  (optional) string of the path to a directory containing the trusted
  SSL CA certificates in PEM format. Expanded with
  [`normalizePath()`](https://rdrr.io/r/base/normalizePath.html).

- ssl.cipher:

  (optional) string list of permitted ciphers to use for SSL encryption.

- ssl.mode:

  (optional) string, how to secure the connection with TLS, modeled
  after the `--ssl-mode` option of the `mysql` command-line client:

  - `NULL` (default): keep the default of the client library. MariaDB
    Connector/C 3.4 and later use TLS and verify the server certificate,
    earlier versions use TLS only if one of the `ssl.*` arguments is
    given; the MySQL client library uses TLS if the server supports it.

  - `"disabled"`: do not use TLS. Cannot be combined with the other
    `ssl.*` arguments.

  - `"preferred"`: use TLS if the server supports it, without verifying
    the server certificate.

  - `"required"`: fail if the connection cannot use TLS, but do not
    verify the server certificate. Use this for a server with
    `require_secure_transport = ON` or with a self-signed certificate.
    With MariaDB Connector/C, a missing TLS layer is detected only after
    authentication, so the credentials may already have been sent
    unencrypted; `"verify_identity"` with `ssl.ca` fails before
    authentication.

  - `"verify_ca"`: like `"required"`, and also verify the server
    certificate against the CA given in `ssl.ca` or `ssl.capath`. Only
    available with the MySQL client library.

  - `"verify_identity"`: like `"verify_ca"`, and also check that the
    host name matches the server certificate. Without `ssl.ca` or
    `ssl.capath`, MariaDB Connector/C 3.4 and later accept an untrusted
    certificate for the hosts `127.0.0.1` and `::1`.

  Not all client libraries support all modes, an unsupported mode is an
  error. Cannot be combined with the `CLIENT_SSL` or
  `CLIENT_SSL_VERIFY_SERVER_CERT` flags in `client.flag`. Option files,
  see `group` and `default.file`, are read when connecting. With MariaDB
  Connector/C, their TLS settings take precedence over `ssl.mode`. The
  MySQL client library 8.0 ignores `ssl-mode` in an option file, but
  applies settings such as `ssl-ca` and `ssl-cipher`.

- ...:

  Unused, needed for compatibility with generic.

- groups:

  deprecated, use `group` instead.

- load_data_local_infile:

  Set to `TRUE` to use `LOAD DATA LOCAL INFILE` in
  [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  and
  [`dbAppendTable()`](https://dbi.r-dbi.org/reference/dbAppendTable.html)
  by default. This capability is disabled by default on the server side
  for recent versions of MySQL Server.

- bigint:

  The R type that 64-bit integer types should be mapped to, default is
  [bit64::integer64](https://bit64.r-lib.org/reference/bit64-package.html),
  which allows the full range of 64 bit integers. This applies to BIGINT
  columns only: INT UNSIGNED columns, and expressions the server types
  as INT UNSIGNED such as `CONNECTION_ID()` and `CRC32()`, are returned
  as numeric, which holds their full range exactly.

- timeout:

  Connection timeout, in seconds. Use `Inf` or a negative value for no
  timeout.

- timezone:

  (optional) time zone for the connection, the default corresponds to
  UTC. Set this argument if your server or database is configured with a
  different time zone than UTC. Set to `NULL` to automatically determine
  the server time zone.

- timezone_out:

  The time zone returned to R. The default is to use the value of the
  `timezone` argument, `"+00:00"` is converted to `"UTC"` If you want to
  display datetime values in the local timezone, set to
  [`Sys.timezone()`](https://rdrr.io/r/base/timezones.html) or `""`.
  This setting does not change the time values returned, only their
  display.

- reconnect:

  (experimental) Set to `TRUE` to use `MYSQL_OPT_RECONNECT` to enable
  automatic reconnection. This is experimental and could be dangerous if
  the connection is lost in the middle of a transaction.

- mysql:

  Set to `TRUE`/`FALSE` to connect to a MySQL server or to a MariaDB
  server, respectively. The RMariaDB package supports both MariaDB and
  MySQL servers, but the SQL dialect and other details vary. The default
  is to assume MariaDB if the version is \>= 10.0.0, and MySQL
  otherwise.

## Value

`MariaDB()` returns an object of class
[MariaDBDriver](https://rmariadb.r-dbi.org/dev/reference/MariaDBDriver-class.md).
[`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) returns
an object of class
[MariaDBConnection](https://rmariadb.r-dbi.org/dev/reference/MariaDBConnection-class.md),
or of its subclass `"MySQLConnection"` for a MySQL server.

## Time zones

MySQL and MariaDB support named time zones, they must be installed on
the server. See
<https://dev.mysql.com/doc/mysql-g11n-excerpt/8.0/en/time-zone-support.html>
for more details. Without installation, time zone support is restricted
to UTC offset, which cannot take into account DST offsets.

## Secure passwords

Avoid storing passwords hard-coded in the code, use e.g. the keyring
package to store and retrieve passwords in a secure way.

The MySQL client library (but not MariaDB) supports a `.mylogin.cnf`
file that can be passed in the `default.file` argument. This file can
contain an obfuscated password, which is not a secure way to store
passwords but may be acceptable if the user is aware of the
restrictions. The availability of this feature depends on the client
library used for compiling the RMariaDB package. Windows and macOS
binaries on CRAN are compiled against the MariaDB Connector/C client
library which do not support this feature.

## References

Configuration files: "Configuring MariaDB with Option Files" in the
MariaDB documentation.

## Examples

``` r
if (mariadbHasDefault()) {
  # connect to a database and load some data
  con <- dbConnect(RMariaDB::MariaDB(), dbname = "test")
  dbWriteTable(con, "USArrests", datasets::USArrests, temporary = TRUE)

  # query
  rs <- dbSendQuery(con, "SELECT * FROM USArrests")
  d1 <- dbFetch(rs, n = 10)      # extract data in chunks of 10 rows
  dbHasCompleted(rs)
  d2 <- dbFetch(rs, n = -1)      # extract all remaining data
  dbHasCompleted(rs)
  dbClearResult(rs)
  dbListTables(con)

  # clean up
  dbDisconnect(con)
}
if (FALSE) { # \dontrun{
# Connect to a MariaDB database running locally
con <- dbConnect(RMariaDB::MariaDB(), dbname = "mydb")
# Connect to a remote database with username and password
con <- dbConnect(RMariaDB::MariaDB(),
  host = "mydb.mycompany.com",
  user = "abc", password = "def"
)
# But instead of supplying the username and password in code, it's usually
# better to set up a group in your .my.cnf (usually located in your home
# directory). Then it's less likely you'll inadvertently share them.
con <- dbConnect(RMariaDB::MariaDB(), group = "test")

# To connect to a remote database and require the use of TLS,
# verifying the server certificate against a CA certificate
# (and an example of using environment variables for your sensitive info)
con <- dbConnect(RMariaDB::MariaDB(),
  dbname = Sys.getenv('DB_NAME'),
  host = Sys.getenv('DB_HOST'),
  user = Sys.getenv('DB_USER'),
  password = Sys.getenv('DB_PASSWORD'),
  ssl.mode = "verify_identity",
  ssl.ca = "~/certs/server-ca.pem"
)

# Always cleanup by disconnecting the database
dbDisconnect(con)
} # }

# All examples use the rs-dbi group by default.
if (mariadbHasDefault()) {
  con <- dbConnect(RMariaDB::MariaDB(), dbname = "test")
  con
  dbDisconnect(con)
}
```
