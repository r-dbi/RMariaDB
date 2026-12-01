# Check if default database is available.

RMariaDB examples and tests connect to a database defined by the
`rs-dbi` group in `~/.my.cnf`. This function checks if that database is
available, and if not, displays an informative message.
`mariadbDefault()` works similarly but throws a testthat skip condition
on failure, making it suitable for use in tests.

## Usage

``` r
mariadbHasDefault()

mariadbDefault()
```

## Value

`mariadbHasDefault()` returns `TRUE` or `FALSE`. `mariadbDefault()`
returns a connection to the default database, an object of class
[MariaDBConnection](https://rmariadb.r-dbi.org/dev/reference/MariaDBConnection-class.md).

## Examples

``` r
if (mariadbHasDefault()) {
  db <- dbConnect(RMariaDB::MariaDB(), dbname = "test")
  dbListTables(db)
  dbDisconnect(db)
}
#> Warning: A connection from an earlier operation was garbage-collected without dbDisconnect(): call dbDisconnect() when finished working with a connection
#> Warning: A connection from an earlier operation was garbage-collected without dbDisconnect(): call dbDisconnect() when finished working with a connection
```
