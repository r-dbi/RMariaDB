test_that("an error during a fetch reports the server's message (#603)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # MySQL cannot refer to a temporary table twice in one query
  dbExecute(con, "DROP TABLE IF EXISTS t603")
  dbExecute(con, "CREATE TABLE t603 (a INT)")
  on.exit(dbExecute(con, "DROP TABLE t603"), add = TRUE, after = FALSE)
  dbExecute(con, "INSERT INTO t603 VALUES (1), (2), (3), (4), (5), (6)")
  # The subquery returns more than one row from a = 4 on,
  # so the server fails in the middle of the result.
  sql <- "SELECT a, (SELECT 1 FROM t603 t2 WHERE t2.a <= t603.a - 2) AS s FROM t603"

  expect_error(dbGetQuery(con, sql), "Subquery returns more than 1 row [1242]", fixed = TRUE)

  rs <- dbSendQuery(con, sql)
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)
  expect_error(dbFetch(rs), "Subquery returns more than 1 row [1242]", fixed = TRUE)
})
