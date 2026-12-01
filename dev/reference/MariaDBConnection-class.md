# Class MariaDBConnection.

`"MariaDBConnection"` objects are usually created by
[`DBI::dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html).
They represent a connection to a MariaDB or MySQL database.

## Usage

``` r
# S3 method for class 'MariaDBConnection'
format(x, ...)

# S4 method for class 'MariaDBConnection'
dbDisconnect(conn, ...)

# S4 method for class 'MariaDBConnection'
dbGetInfo(dbObj, what = "", ...)

# S4 method for class 'MariaDBConnection'
dbIsValid(dbObj, ...)

# S4 method for class 'MariaDBConnection'
show(object)
```

## Value

[`format()`](https://rdrr.io/r/base/format.html) returns a string that
describes the connection.
[`show()`](https://rdrr.io/r/methods/show.html) prints the connection
and returns `NULL` invisibly.
[`dbGetInfo()`](https://dbi.r-dbi.org/reference/dbGetInfo.html) returns
a named list with details of the connection.
[`dbIsValid()`](https://dbi.r-dbi.org/reference/dbIsValid.html) returns
`TRUE` or `FALSE`, and
[`dbDisconnect()`](https://dbi.r-dbi.org/reference/dbDisconnect.html)
returns `TRUE` invisibly.

## Details

The `"MySQLConnection"` class is a subclass of `"MariaDBConnection"`.
Objects of that class are created by
`dbConnect(MariaDB(), ..., mysql = TRUE)` to indicate that the server is
a MySQL server. The RMariaDB package supports both MariaDB and MySQL
servers, but the SQL dialect and other details vary. The default is to
detect the server type based on the version number.

The older RMySQL package also implements the `"MySQLConnection"` class.
The S4 system is able to distinguish between RMariaDB and RMySQL objects
even if both packages are loaded.
