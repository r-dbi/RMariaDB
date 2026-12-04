#' @section MySQL servers:
#' The type of a result column that is just a placeholder,
#' such as `SELECT ? AS x`,
#' follows the parameter with MariaDB and MySQL servers.
#' With MySQL servers, it differs in these cases:
#'
#' - An integer parameter gives a BIGINT column,
#'   which comes back as [bit64::integer64] by default.
#' - A blob parameter gives a string column.
#' - A `NULL` parameter gives a string column.
#'   If the first set of parameters has an `NA` in such a column,
#'   a later set with a value that is not a string fails with an error,
#'   as for `params = list(c(NA, 1.5))`.
#' - Expressions such as `IF(?, ?, ?)` are typed from all of their arguments.
#'
#' Use `CAST()` in the query for a stable column type.
#'
#' @name query
#' @usage NULL
dbBind_MariaDBResult <- function(res, params, ...) {
  # Empty and NA names are no names, as in the DBI specification for dbBind().
  param_names <- names(params)
  if (any(!is.na(param_names) & param_names != "")) {
    stopc("Cannot use named parameters for anonymous placeholders")
  }

  params <- sql_data(as.list(params), res@conn, warn = TRUE)

  result_bind(res@ptr, params)
  invisible(res)
}

#' @rdname query
#' @export
setMethod("dbBind", "MariaDBResult", dbBind_MariaDBResult)
