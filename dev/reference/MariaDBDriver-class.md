# Class MariaDBDriver with constructor MariaDB.

An MariaDB driver implementing the R database (DBI) API. This class
should always be initialized with the
[`MariaDB()`](https://rmariadb.r-dbi.org/dev/reference/dbConnect-MariaDBDriver-method.md)
function. It returns a singleton that allows you to connect to MariaDB.

## Usage

``` r
# S4 method for class 'MariaDBDriver'
dbGetInfo(dbObj, ...)

# S4 method for class 'MariaDBDriver'
dbIsValid(dbObj, ...)

# S4 method for class 'MariaDBDriver'
dbUnloadDriver(drv, ...)
```

## Value

[`dbGetInfo()`](https://dbi.r-dbi.org/reference/dbGetInfo.html) returns
a named list with the driver and client library versions.
[`dbIsValid()`](https://dbi.r-dbi.org/reference/dbIsValid.html) and
[`dbUnloadDriver()`](https://dbi.r-dbi.org/reference/dbDriver.html)
return `TRUE`.
