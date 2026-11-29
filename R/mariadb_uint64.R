#' Unsigned 64-bit integers
#'
#' @description
#' This class is experimental, its name and methods may change.
#'
#' With the default `bigint = "integer64"` in [dbConnect()],
#' columns of type `BIGINT UNSIGNED` are fetched as double vectors
#' with class `c("mariadb_uint64", "numeric")`.
#' Values up to 2^53 are exact, larger values are rounded to the nearest double.
#' The methods below read the exact values from the fetched data:
#'
#' - `as.character()` and `format()` return exact decimal strings,
#'   and printing shows them.
#' - [bit64::as.integer64()] returns exact values,
#'   and `NA` with a warning for values of 2^63 and above.
#' - Subsetting with `[` keeps the class and the exact values.
#'
#' Where elements are modified, the methods use the new doubles instead,
#' except where a new value rounds to the same double as the fetched value:
#' then the methods still use the fetched value.
#' Values that are not integers in the range from 0 to 2^64 - 1 give `NA`
#' with `as.character()`.
#' Arithmetic and `c()` return plain doubles.
#' From R 4.3.0, arithmetic and comparison with a [bit64::integer64] operand
#' convert the `mariadb_uint64` operand with `as.integer64()`
#' and return integer64 or logical vectors.
#' Earlier versions of R warn about incompatible methods
#' and return wrong results.
#' [saveRDS()] stores the rounded doubles.
#'
#' The other `bigint` values map `BIGINT UNSIGNED` columns
#' to integer (`NA` where a value does not fit), to plain double,
#' or to exact decimal strings.
#'
#' @section Type mapping:
#' The types of expressions follow the same rules as those of columns.
#' With the default `bigint = "integer64"`,
#' `BIGINT UNSIGNED` expressions such as `LAST_INSERT_ID()`
#' and `CAST(... AS UNSIGNED)` of some large values
#' return `mariadb_uint64` vectors.
#' `INT UNSIGNED` expressions such as `CONNECTION_ID()`, `CRC32()`
#' and `CAST(? AS UNSIGNED)` of small values return doubles.
#'
#' @param x A `mariadb_uint64` vector, as returned by [dbFetch()].
#' @param i Indexes, as for [base::Extract].
#' @param ... Passed on to [print()] for `print()`, ignored otherwise.
#' @name mariadb_uint64
#' @examples
#' if (mariadbHasDefault()) {
#'   con <- dbConnect(RMariaDB::MariaDB(), dbname = "test")
#'
#'   x <- dbGetQuery(con, "SELECT CAST(18446744073709551615 AS UNSIGNED) AS x")$x
#'   x
#'   as.character(x)
#'   bit64::as.integer64(x)
#'
#'   dbDisconnect(con)
#' }
NULL

#' @rdname mariadb_uint64
#' @export
as.character.mariadb_uint64 <- function(x, ...) {
  if (inherits(x, "integer64")) {
    return(as.character(uint64_integer64(x)))
  }
  out <- uint64_to_character_(x)
  names(out) <- names(x)
  out
}

#' @rdname mariadb_uint64
#' @export
format.mariadb_uint64 <- function(x, ...) {
  if (inherits(x, "integer64")) {
    return(format(uint64_integer64(x), ...))
  }
  out <- as.character(x)
  out[is.na(out)] <- "NA"
  format(out, justify = "right")
}

#' @rdname mariadb_uint64
#' @export
print.mariadb_uint64 <- function(x, ...) {
  if (inherits(x, "integer64")) {
    print(uint64_integer64(x), ...)
    return(invisible(x))
  }
  cat("<mariadb_uint64>\n")
  if (length(x) == 0) {
    cat("numeric(0)\n")
  } else {
    print(format(x), quote = FALSE, ...)
  }
  invisible(x)
}

#' @rdname mariadb_uint64
#' @export
`[.mariadb_uint64` <- function(x, i, ...) {
  if (inherits(x, "integer64")) {
    return(uint64_integer64(x)[i, ...])
  }
  inner <- altrep_unwrap_(x)
  if (is.null(inner)) {
    out <- NextMethod()
  } else {
    # R subsets wrapper objects through their doubles,
    # subset the wrapped vector to keep the exact values
    pos <- seq_along(x)
    names(pos) <- names(x)
    pos <- pos[i]
    out <- .subset(inner, unname(pos))
    names(out) <- names(pos)
  }
  oldClass(out) <- oldClass(x)
  out
}

# Arithmetic and comparison work on the doubles and return plain vectors.
# They operate on unclassed copies,
# so that the operators do not dispatch to this method again.
# With an integer64 operand, they convert the other operand with
# as.integer64() and dispatch to bit64.
#' @rdname mariadb_uint64
#' @param e1,e2 Operands.
#' @export
Ops.mariadb_uint64 <- function(e1, e2) {
  if (inherits(e1, "integer64") || (!missing(e2) && inherits(e2, "integer64"))) {
    e1 <- uint64_integer64(e1)
    if (missing(e2)) {
      return(get(.Generic)(e1))
    }
    e2 <- uint64_integer64(e2)
    return(get(.Generic)(e1, e2))
  }
  if (inherits(e1, "mariadb_uint64")) {
    e1 <- unclass(e1)
  }
  if (missing(e2)) {
    return(get(.Generic)(e1))
  }
  if (inherits(e2, "mariadb_uint64")) {
    e2 <- unclass(e2)
  }
  get(.Generic)(e1, e2)
}

#' @rdname mariadb_uint64
#' @importFrom bit64 as.integer64
#' @export
as.integer64.mariadb_uint64 <- function(x, ...) {
  if (inherits(x, "integer64")) {
    return(uint64_integer64(x))
  }
  out <- uint64_to_integer64_(x)
  if (out$n_overflow > 0) {
    warning(
      out$n_overflow,
      " value(s) of 2^63 or above cannot be represented as integer64, ",
      "returning NA.",
      call. = FALSE
    )
  }
  value <- out$value
  oldClass(value) <- "integer64"
  names(value) <- names(x)
  value
}

# Selects this method over the one of bit64 for `x <op> y`
# where x is a mariadb_uint64 and y an integer64.
# For `y <op> x`, bit64's chooseOpsMethod() selects bit64's method.
# The generic is available from R 4.3.0.
#' @rawNamespace if (getRversion() >= "4.3.0") S3method(chooseOpsMethod, mariadb_uint64)
#' @exportS3Method NULL
chooseOpsMethod.mariadb_uint64 <- function(x, y, mx, my, cl, reverse) {
  inherits(y, "integer64")
}

# Converts a mariadb_uint64 operand to integer64.
# bit64's operators keep the attributes of the longer operand,
# so their results can have the class
# c("mariadb_uint64", "numeric", "integer64"): these are integer64.
uint64_integer64 <- function(x) {
  if (!inherits(x, "mariadb_uint64")) {
    return(x)
  }
  if (inherits(x, "integer64")) {
    oldClass(x) <- "integer64"
    return(x)
  }
  as.integer64(x)
}
