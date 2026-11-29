test_that("a failed rebind of a query leaves the result unbound (#614)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # The uncorrelated subquery in WHERE is evaluated by mysql_stmt_execute(),
  # and returns two rows for a parameter of 1
  rs <- dbSendQuery(
    con,
    "SELECT 1 AS x FROM (SELECT 1 AS b) u WHERE 2 = (SELECT a FROM (SELECT 1 AS a UNION ALL SELECT 2) t WHERE a >= ?)"
  )
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  dbBind(rs, list(2L))
  expect_equal(dbFetch(rs)$x, 1L)

  expect_error(dbBind(rs, list(1L)), "Subquery returns more than 1 row")
  expect_false(dbHasCompleted(rs))
  expect_error(dbFetch(rs), "Query needs to be bound before fetching")

  dbBind(rs, list(2L))
  expect_equal(dbFetch(rs)$x, 1L)
  expect_true(dbHasCompleted(rs))
})
