#' @section MySQL servers:
#' MySQL servers type a result column that is just a placeholder,
#' such as `SELECT ? AS x`,
#' differently from MariaDB servers:
#'
#' - An integer parameter in such a column comes back as a 64-bit integer,
#'   by default [bit64::integer64].
#' - The type of the column comes from the first execution.
#'   A leading `NA` gives character values,
#'   and a later value of another type may be converted silently by the server,
#'   for instance in `IF()`.
#' - Blob parameters come back as character (#642).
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
