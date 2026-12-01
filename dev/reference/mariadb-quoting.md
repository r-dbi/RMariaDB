# Quote MariaDB strings and identifiers.

In MariaDB, identifiers are enclosed in backticks, e.g. `` `x` ``.

## Usage

``` r
# S4 method for class 'MariaDBConnection,Id'
dbQuoteIdentifier(conn, x, ...)

# S4 method for class 'MariaDBConnection,SQL'
dbQuoteIdentifier(conn, x, ...)

# S4 method for class 'MariaDBConnection,character'
dbQuoteIdentifier(conn, x, ...)

# S4 method for class 'MariaDBConnection'
dbQuoteLiteral(conn, x, ...)

# S4 method for class 'MariaDBConnection,SQL'
dbQuoteString(conn, x, ...)

# S4 method for class 'MariaDBConnection,character'
dbQuoteString(conn, x, ...)

# S4 method for class 'MariaDBConnection,SQL'
dbUnquoteIdentifier(conn, x, ...)
```

## Value

[`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html),
[`dbQuoteLiteral()`](https://dbi.r-dbi.org/reference/dbQuoteLiteral.html)
and
[`dbQuoteString()`](https://dbi.r-dbi.org/reference/dbQuoteString.html)
return an [SQL](https://dbi.r-dbi.org/reference/SQL.html) object.
[`dbUnquoteIdentifier()`](https://dbi.r-dbi.org/reference/dbUnquoteIdentifier.html)
returns a list of [Id](https://dbi.r-dbi.org/reference/Id.html) objects.

## Examples

``` r
if (mariadbHasDefault()) {
  con <- dbConnect(RMariaDB::MariaDB())
  dbQuoteIdentifier(con, c("a b", "a`b"))
  dbQuoteString(con, c("a b", "a'b"))
  dbDisconnect(con)
}
#> Warning: A connection from an earlier operation was garbage-collected without dbDisconnect(): call dbDisconnect() when finished working with a connection
```
