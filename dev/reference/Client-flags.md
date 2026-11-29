# Client flags

Use for the `client.flag` argument to
[`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html),
multiple flags can be combined with `+` or
[`bitwOr()`](https://rdrr.io/r/base/bitwise.html). The flags are
provided for completeness. To enforce SSL for the DB connection, add the
flag `CLIENT_SSL`.

## Details

By default, the server rejects some built-in functions, such as
`EXTRACT` and `COUNT`, if a space separates the function name from the
opening parenthesis, as in `SELECT EXTRACT (YEAR FROM date_col)`. The
error is a syntax error (1064). Add the flag `CLIENT_IGNORE_SPACE` to
make the server ignore such spaces for the connection. Alternatively,
run `SET SESSION sql_mode = CONCAT(@@sql_mode, ',IGNORE_SPACE')` after
connecting. With this setting, the names of built-in functions become
reserved words, so a table or column with such a name must be quoted
with backticks. See <https://mariadb.com/kb/en/sql-mode/#ignore_space>
for details.

## See also

The `flags` argument at
https://mariadb.com/kb/en/library/mysql_real_connect.

## Examples

``` r
if (FALSE) { # \dontrun{
library(DBI)
library(RMariaDB)
con1 <- dbConnect(MariaDB(), client.flag = CLIENT_COMPRESS)
con2 <- dbConnect(
  MariaDB(),
  client.flag = bitwOr(CLIENT_COMPRESS, CLIENT_SSL)
)

# Allow a space between a function name and the opening parenthesis
con3 <- dbConnect(MariaDB(), client.flag = CLIENT_IGNORE_SPACE)
dbGetQuery(con3, "SELECT EXTRACT (YEAR FROM DATE '2024-01-15') AS y")
} # }
```
