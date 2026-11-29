test_that("an error during a fetch reports the server's message (#603)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_mysql_server(
    con,
    "MySQL server: can't reopen a TEMPORARY table (#638)"
  )

  dbExecute(con, "CREATE TEMPORARY TABLE t603 (a INT)")
  dbExecute(con, "INSERT INTO t603 VALUES (1), (2), (3), (4), (5), (6)")
  # The subquery returns more than one row from a = 4 on,
  # so the server fails in the middle of the result.
  sql <- "SELECT a, (SELECT 1 FROM t603 t2 WHERE t2.a <= t603.a - 2) AS s FROM t603"

  expect_error(dbGetQuery(con, sql), "Subquery returns more than 1 row [1242]", fixed = TRUE)

  rs <- dbSendQuery(con, sql)
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)
  expect_error(dbFetch(rs), "Subquery returns more than 1 row [1242]", fixed = TRUE)
})

test_that("a string with an embedded NUL fails the fetch", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  sql <- "SELECT CONVERT(CONCAT('a', CHAR(0 USING utf8mb4), 'b') USING utf8mb4) AS s"
  expect_error(dbGetQuery(con, sql), "embedded nul in string: 'a\\0b'", fixed = TRUE)

  # The connection remains usable
  expect_equal(dbGetQuery(con, "SELECT 1 AS x"), data.frame(x = 1L))
})
