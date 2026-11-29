# A connection with the given `bigint`,
# disconnected when `.local_envir` exits.
local_mariadb_bigint <- function(bigint, .local_envir = parent.frame()) {
  con <- mariadb_default(bigint = bigint)
  withr::defer(dbDisconnect(con), envir = .local_envir)
  con
}
