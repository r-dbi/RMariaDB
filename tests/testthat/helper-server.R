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

# Whether the test server is reachable, probed once per session.
test_server_available <- local({
  available <- NULL
  function() {
    if (is.null(available)) {
      available <<- tryCatch(
        {
          con <- mariadb_default()
          dbDisconnect(con)
          TRUE
        },
        error = function(e) FALSE
      )
    }
    available
  }
})

# Whether CI started a test server, which the tests then require (custom/after-install).
test_server_required <- function() {
  identical(Sys.getenv("RMARIADB_TEST_SERVER"), "true")
}

# Skips a test when the test server is unreachable,
# for example in R CMD check without a server.
# Where CI started a server, the test runs and fails if it cannot connect.
skip_if_no_server <- function() {
  if (test_server_required()) {
    return(invisible())
  }
  testthat::skip_if_not(test_server_available(), "Test database not available")
}
