# Some results differ between MariaDB and MySQL servers
is_mariadb_server <- function(con) {
  version <- dbGetQuery(con, "SELECT VERSION() AS v")$v
  grepl("mariadb", version, ignore.case = TRUE)
}
