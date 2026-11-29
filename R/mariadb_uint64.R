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
#' The exact values are kept as long as the vector is not modified.
#' Arithmetic and `c()` return plain doubles.
#' After assignment to elements, the methods work on the rounded doubles.
#' [saveRDS()] stores the rounded doubles.
#'
#' The other `bigint` values map `BIGINT UNSIGNED` columns
#' to integer (`NA` where a value does not fit), to plain double,
#' or to exact decimal strings.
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
  out <- uint64_to_character_(x)
  if (is.null(out)) {
    # No exact values available, the doubles are integers
    out <- sprintf("%.0f", unclass(x))
    out[is.na(x)] <- NA_character_
  }
  names(out) <- names(x)
  out
}

#' @rdname mariadb_uint64
#' @export
format.mariadb_uint64 <- function(x, ...) {
  out <- as.character(x)
  out[is.na(out)] <- "NA"
  format(out, justify = "right")
}

#' @rdname mariadb_uint64
#' @export
print.mariadb_uint64 <- function(x, ...) {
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
  out <- NextMethod()
  oldClass(out) <- oldClass(x)
  out
}

# Arithmetic and comparison work on the doubles and return plain vectors.
# They operate on unclassed copies, which read the same storage,
# so that the internal code does not detach the original from its storage.
#' @rdname mariadb_uint64
#' @param e1,e2 Operands.
#' @export
Ops.mariadb_uint64 <- function(e1, e2) {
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
  out <- uint64_to_integer64_(x)
  if (is.null(out)) {
    return(as.integer64(unclass(x)))
  }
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
