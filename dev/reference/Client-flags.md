# Client flags

Use for the `client.flag` argument to
[`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html),
multiple flags can be combined with `+` or
[`bitwOr()`](https://rdrr.io/r/base/bitwise.html). The flags are
provided for completeness.

## Details

To control TLS, use the `ssl.mode` argument to
[dbConnect()](https://rmariadb.r-dbi.org/dev/reference/dbConnect-MariaDBDriver-method.md)
instead of the flags `CLIENT_SSL` and `CLIENT_SSL_VERIFY_SERVER_CERT`.
With the MySQL client library, `CLIENT_SSL` corresponds to
`ssl.mode = "required"`. With MariaDB Connector/C, `CLIENT_SSL` requests
TLS but keeps the default verification of the server certificate, which
Connector/C 3.4 and later turn on. If verification is off and the server
does not support TLS, Connector/C falls back to an unencrypted
connection. `CLIENT_SSL_VERIFY_SERVER_CERT` corresponds to
`ssl.mode = "verify_identity"` with both libraries.

By default, the server rejects some built-in functions, such as
`EXTRACT` and `COUNT`, if a space separates the function name from the
opening parenthesis, as in `SELECT EXTRACT (YEAR FROM date_col)`. The
error is a syntax error (1064). Add the flag `CLIENT_IGNORE_SPACE` to
make the server ignore such spaces for the connection. Alternatively,
run `SET SESSION sql_mode = CONCAT(@@sql_mode, ',IGNORE_SPACE')` after
connecting. With this setting, the names of built-in functions become
reserved words, so a table or column with such a name must be quoted
with backticks. See
<https://mariadb.com/docs/server/server-management/variables-and-modes/sql_mode#ignore_space>
for details.

## See also

The `flags` argument of `mysql_real_connect()` in the MariaDB
Connector/C documentation.

## Examples

``` r
if (FALSE) { # \dontrun{
library(DBI)
library(RMariaDB)
con1 <- dbConnect(MariaDB(), client.flag = CLIENT_COMPRESS)
con2 <- dbConnect(
  MariaDB(),
  client.flag = bitwOr(CLIENT_COMPRESS, CLIENT_FOUND_ROWS)
)

# Allow a space between a function name and the opening parenthesis
con3 <- dbConnect(MariaDB(), client.flag = CLIENT_IGNORE_SPACE)
dbGetQuery(con3, "SELECT EXTRACT (YEAR FROM DATE '2024-01-15') AS y")
} # }
```
