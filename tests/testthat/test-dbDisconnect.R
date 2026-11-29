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

test_that("a query or dbDisconnect() from an interrupt handler stops dbFetch() cleanly (#621)", {
  skip_on_cran()
  skip_on_os("windows")

  # 10000 rows, the fetch checks for interrupts every 1024 rows
  digits <- "(SELECT 0 AS x UNION ALL SELECT 1 UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4 UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8 UNION ALL SELECT 9)"
  sql <- paste0(
    "SELECT a.x + 10 * b.x + 100 * c.x + 1000 * d.x AS n FROM ",
    paste0(digits, " ", letters[1:4], collapse = ", ")
  )

  actions <- c("send", "disconnect")
  # A MariaDB server on macOS can crash when libmysqlclient closes the
  # connection while rows are still streaming (#651)
  client_version <- mariadbClientLibraryVersions()[[2]]
  if (Sys.info()[["sysname"]] == "Darwin" && client_version >= 50000) {
    actions <- "send"
  }

  for (action in actions) {
    # The interrupt must be handled inside the fetch loop. R can also handle it
    # before the fetch starts, then the fetch fails as for any closed result:
    # try again, and skip if the signal always misses
    hit <- FALSE
    for (attempt in 1:10) {
      conn <- mariadbDefault()
      rs <- dbSendQuery(conn, sql)
      handled <- 0L
      msg <- tryCatch(
        withCallingHandlers(
          {
            tools::pskill(Sys.getpid(), tools::SIGINT)
            # Call the fetch directly to leave as little room as possible
            # between the signal and the fetch loop
            RMariaDB:::result_fetch(rs@ptr, -1L)
            "no error"
          },
          interrupt = function(c) {
            handled <<- handled + 1L
            suppressWarnings(
              if (action == "send") {
                dbClearResult(dbSendQuery(conn, "SELECT 1"))
              } else {
                dbDisconnect(conn)
              }
            )
            invokeRestart("resume")
          }
        ),
        error = conditionMessage
      )
      if (grepl("while it was being fetched", msg)) {
        hit <- TRUE
        break
      }
      suppressWarnings(dbDisconnect(conn))
    }
    skip_if_not(hit, "The interrupt was never handled inside the fetch loop")

    expect_equal(handled, 1L)
    expect_match(msg, "The result was closed while it was being fetched")
    expect_false(dbIsValid(rs))
    expect_warning(dbClearResult(rs), "already closed")
    if (action == "send") {
      expect_true(dbIsValid(conn))
      expect_equal(dbGetQuery(conn, "SELECT 1 AS a")$a, 1L)
      dbDisconnect(conn)
    } else {
      expect_false(dbIsValid(conn))
    }
  }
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
