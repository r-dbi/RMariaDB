test_that("results of a closed connection fail cleanly (#615)", {
  queries <- list(
    list(sql = "SELECT 1 AS a", statement = FALSE, immediate = FALSE),
    list(sql = "SELECT 1 AS a", statement = FALSE, immediate = TRUE),
    list(sql = "SET @a = 1", statement = TRUE, immediate = FALSE),
    list(sql = "SET @a = 1", statement = TRUE, immediate = TRUE),
    list(sql = "SELECT ? AS a", statement = FALSE, immediate = FALSE)
  )

  for (q in queries) {
    conn <- mariadbDefault()
    send <- if (q$statement) dbSendStatement else dbSendQuery
    rs <- send(conn, q$sql, immediate = q$immediate)
    expect_true(dbIsValid(rs))

    expect_warning(dbDisconnect(conn), "closed with the connection")
    expect_false(dbIsValid(conn))
    expect_false(dbIsValid(rs))

    msg <- "connection of this result has been closed"
    expect_error(dbFetch(rs), msg)
    expect_error(dbBind(rs, list(1L)), msg)
    expect_error(dbColumnInfo(rs), msg)
    expect_error(dbGetRowCount(rs), msg)
    expect_error(dbGetRowsAffected(rs), msg)
    expect_error(dbHasCompleted(rs), msg)

    expect_warning(expect_true(dbClearResult(rs)), "already closed")
    expect_false(dbIsValid(rs))
  }

  # The finalizer of a result of a closed connection is safe too
  conn <- mariadbDefault()
  rs <- dbSendQuery(conn, "SELECT 1 AS a")
  expect_warning(dbDisconnect(conn), "closed with the connection")
  rm(rs)
  gc()
  succeed()
})

test_that("dbBind() on a result cancelled by a newer query fails cleanly (#622)", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  rs <- dbSendQuery(conn, "SELECT ? AS x")
  expect_warning(dbGetQuery(conn, "SELECT 1 AS y"), "Cancelling previous query")
  expect_false(dbIsValid(rs))

  expect_error(dbBind(rs, list(1L)), "Inactive result set")
  expect_error(dbFetch(rs), "Inactive result set")
  expect_warning(dbClearResult(rs), "already closed")
})

test_that("dbDisconnect() doesn't read the remaining rows of a result", {
  skip_on_cran()

  # The SEQUENCE engine is MariaDB-only
  conn <- mariadbDefault()
  version <- dbGetQuery(conn, "SELECT VERSION() AS v")$v
  dbDisconnect(conn)
  skip_if_not(grepl("mariadb", version, ignore.case = TRUE), "MariaDB only")

  # dbSendQuery() always uses a prepared statement:
  # immediate = TRUE would read all rows in dbSendQuery() anyway
  conn <- mariadbDefault()
  rs <- dbSendQuery(conn, "SELECT seq FROM seq_1_to_20000000")
  expect_equal(nrow(dbFetch(rs, 1)), 1)

  time <- system.time(
    expect_warning(dbDisconnect(conn), "closed with the connection")
  )
  expect_lt(time[["elapsed"]], 0.5)
  expect_false(dbIsValid(rs))
  expect_warning(dbClearResult(rs), "already closed")
})

test_that("methods of a closed connection fail cleanly (#637)", {
  conn <- mariadbDefault()
  dbDisconnect(conn)
  expect_false(dbIsValid(conn))

  msg <- "Invalid or closed connection"
  expect_error(dbSendQuery(conn, "SELECT 1"), msg)
  expect_error(dbSendStatement(conn, "SET @a = 1"), msg)
  expect_error(dbGetQuery(conn, "SELECT 1"), msg)
  expect_error(dbExecute(conn, "SET @a = 1"), msg)
  expect_error(dbBegin(conn), msg)
  expect_error(dbCommit(conn), msg)
  expect_error(dbRollback(conn), msg)
  expect_error(dbQuoteString(conn, "a"), msg)
  expect_error(dbGetInfo(conn), msg)
  expect_error(dbWriteTable(conn, "test637", data.frame(a = 1L)), msg)
  expect_error(dbExistsTable(conn, "test637"), msg)

  expect_warning(dbDisconnect(conn), "Already disconnected")
})
