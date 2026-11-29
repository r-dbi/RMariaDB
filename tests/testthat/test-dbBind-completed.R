test_that("dbHasCompleted() loop fetches all rows after dbBind() of a query (#602)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # MariaDB keeps an integer placeholder integer across rebinds,
  # MySQL needs a CAST() for a stable column type
  if (is_mariadb_server(con)) {
    sql <- "SELECT ? AS x"
    as_x <- identity
  } else {
    sql <- "SELECT CAST(? AS CHAR) AS x"
    as_x <- as.integer
  }
  rs <- dbSendQuery(con, sql)
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  dbBind(rs, list(1:3))
  expect_false(dbHasCompleted(rs))
  expect_equal(dbGetRowCount(rs), 0)

  out <- NULL
  while (!dbHasCompleted(rs)) {
    out <- c(out, dbFetch(rs, n = 2)$x)
  }
  expect_identical(as_x(out), 1:3)
  expect_equal(dbGetRowCount(rs), 3)

  dbBind(rs, list(4:5))
  expect_false(dbHasCompleted(rs))
  expect_equal(dbGetRowCount(rs), 0)

  out <- NULL
  while (!dbHasCompleted(rs)) {
    out <- c(out, dbFetch(rs, n = 1)$x)
  }
  expect_identical(as_x(out), 4:5)
  expect_equal(dbGetRowCount(rs), 2)
})

test_that("dbGetRowCount() counts the rows since the last dbBind() of a query (#602)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # MariaDB keeps an integer placeholder integer across rebinds,
  # MySQL needs a CAST() for a stable column type
  if (is_mariadb_server(con)) {
    sql <- "SELECT ? AS x"
    as_x <- identity
  } else {
    sql <- "SELECT CAST(? AS CHAR) AS x"
    as_x <- as.integer
  }
  rs <- dbSendQuery(con, sql)
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  dbBind(rs, list(1:3))
  expect_equal(nrow(dbFetch(rs)), 3)
  expect_equal(dbGetRowCount(rs), 3)
  expect_true(dbHasCompleted(rs))

  dbBind(rs, list(1:2))
  expect_equal(nrow(dbFetch(rs)), 2)
  expect_equal(dbGetRowCount(rs), 2)
  expect_true(dbHasCompleted(rs))

  # Rebinding without fetching first
  dbBind(rs, list(1:4))
  dbBind(rs, list(1L))
  expect_identical(as_x(dbFetch(rs)$x), 1L)
  expect_equal(dbGetRowCount(rs), 1)

  dbBind(rs, list(integer()))
  expect_true(dbHasCompleted(rs))
  expect_equal(nrow(dbFetch(rs)), 0)
  expect_equal(dbGetRowCount(rs), 0)
})

test_that("dbBind() of a statement completes and counts per binding (#602)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE test_bind_602 (x INTEGER)")

  rs <- dbSendStatement(con, "INSERT INTO test_bind_602 VALUES (?)")

  dbBind(rs, list(1:3))
  expect_true(dbHasCompleted(rs))
  expect_equal(dbGetRowsAffected(rs), 3)
  expect_equal(dbGetRowCount(rs), 0)

  dbBind(rs, list(4:5))
  expect_true(dbHasCompleted(rs))
  expect_equal(dbGetRowsAffected(rs), 2)
  expect_equal(dbGetRowCount(rs), 0)
  dbClearResult(rs)

  expect_equal(dbGetQuery(con, "SELECT COUNT(*) AS n FROM test_bind_602")$n, 5)
})
