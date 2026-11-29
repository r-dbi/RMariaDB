test_that("bigint = 'integer' warns when values do not fit into an integer", {
  con <- mariadb_default(bigint = "integer")
  on.exit(DBI::dbDisconnect(con))

  DBI::dbExecute(con, "CREATE TEMPORARY TABLE bigint_out (x BIGINT, y BIGINT)")
  DBI::dbExecute(con, "INSERT INTO bigint_out VALUES (3000000000, 1), (1, NULL), (NULL, 2)")

  expect_warning(
    res <- DBI::dbGetQuery(con, "SELECT x, y FROM bigint_out"),
    "Column `x`: 1 integer64 value\\(s\\) are out of range"
  )
  expect_identical(res$x, c(NA, 1L, NA))
  expect_identical(res$y, c(1L, NA, 2L))
})

test_that("bigint = 'integer' does not warn for in-range and NULL values", {
  con <- mariadb_default(bigint = "integer")
  on.exit(DBI::dbDisconnect(con))

  DBI::dbExecute(con, "CREATE TEMPORARY TABLE bigint_in (x BIGINT)")
  DBI::dbExecute(con, "INSERT INTO bigint_in VALUES (2147483647), (-2147483647), (NULL)")

  expect_no_warning(res <- DBI::dbGetQuery(con, "SELECT x FROM bigint_in"))
  expect_identical(res$x, c(2147483647L, -2147483647L, NA))
})
