# Skips a test on a MySQL server, which differs from MariaDB
# in ways some tests depend on (#638).
skip_if_mysql_server <- function(
  con,
  message = "MySQL server: placeholder typing differs (#638)"
) {
  v <- dbGetQuery(con, "SELECT VERSION() AS v")$v
  if (!grepl("mariadb", v, ignore.case = TRUE)) {
    testthat::skip(message)
  }
}
