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
