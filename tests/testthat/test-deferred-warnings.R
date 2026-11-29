test_that("dbClearResult() from a warning handler during dbFetch() works (#601)", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  for (immediate in c(FALSE, TRUE)) {
    rs <- dbSendStatement(conn, "SET @a = 1", immediate = immediate)
    messages <- character()
    res <- withCallingHandlers(
      dbFetch(rs),
      warning = function(w) {
        # Only our warning, unrelated ones are not under test
        if (!grepl("dbExecute()", conditionMessage(w), fixed = TRUE)) {
          return()
        }
        messages <<- c(messages, conditionMessage(w))
        dbClearResult(rs)
        invokeRestart("muffleWarning")
      }
    )

    expect_equal(
      messages,
      "Use dbExecute() instead of dbGetQuery() for statements, and also avoid dbFetch()"
    )
    expect_equal(nrow(res), 0L)
    expect_false(dbIsValid(rs))
    expect_true(dbIsValid(conn))
    expect_equal(dbGetQuery(conn, "SELECT @a AS a")$a, 1)
  }
})

test_that("dbFetch() still warns for statements (#601)", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  for (immediate in c(FALSE, TRUE)) {
    rs <- dbSendStatement(conn, "SET @a = 1", immediate = immediate)
    expect_warning(
      res <- dbFetch(rs),
      "Use dbExecute() instead of dbGetQuery() for statements",
      fixed = TRUE
    )
    expect_equal(nrow(res), 0L)
    expect_true(dbIsValid(rs))
    dbClearResult(rs)
  }
})

test_that("a warning turned into an error leaves the result usable (#601)", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  for (immediate in c(FALSE, TRUE)) {
    rs <- dbSendStatement(conn, "SET @a = 1", immediate = immediate)
    # A leak warning from a connection that an earlier test left to the
    # garbage collector may surface with this call (#653): keep it a warning.
    withr::with_options(
      list(warn = 2),
      withCallingHandlers(
        expect_error(dbFetch(rs), "Use dbExecute()", fixed = TRUE),
        warning = function(w) {
          if (grepl("garbage-collected without dbDisconnect()", conditionMessage(w), fixed = TRUE)) {
            invokeRestart("muffleWarning")
          }
        }
      )
    )
    expect_true(dbIsValid(rs))
    dbClearResult(rs)
    expect_false(dbIsValid(rs))
    expect_equal(dbGetQuery(conn, "SELECT 1 AS a")$a, 1)
  }
})

test_that("dbClearResult() from a handler for cancelling the previous query works (#601)", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  rs1 <- dbSendQuery(conn, "SELECT 1 AS a")
  messages <- character()
  rs2 <- withCallingHandlers(
    dbSendQuery(conn, "SELECT 2 AS a"),
    warning = function(w) {
      if (conditionMessage(w) != "Cancelling previous query") {
        return()
      }
      messages <<- c(messages, conditionMessage(w))
      dbClearResult(rs1)
      invokeRestart("muffleWarning")
    }
  )
  on.exit(dbClearResult(rs2), add = TRUE, after = FALSE)

  expect_equal(messages, "Cancelling previous query")
  expect_false(dbIsValid(rs1))
  expect_equal(dbFetch(rs2)$a, 2)
})

test_that("dbDisconnect() from a handler for cancelling the previous query fails cleanly (#601)", {
  conn <- mariadbDefault()

  rs1 <- dbSendQuery(conn, "SELECT 1 AS a")
  expect_error(
    withCallingHandlers(
      dbSendQuery(conn, "SELECT 2 AS a"),
      warning = function(w) {
        suppressWarnings(dbDisconnect(conn))
        invokeRestart("muffleWarning")
      }
    ),
    "Invalid or closed connection"
  )
  expect_false(dbIsValid(conn))
})

test_that("cancelling the previous query still warns", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  rs1 <- dbSendQuery(conn, "SELECT 1 AS a")
  expect_warning(
    rs2 <- dbSendQuery(conn, "SELECT 2 AS a"),
    "Cancelling previous query",
    fixed = TRUE
  )
  on.exit(dbClearResult(rs2), add = TRUE, after = FALSE)
  expect_false(dbIsValid(rs1))
  expect_equal(dbFetch(rs2)$a, 2)
})

leak_connection <- function() {
  local({
    leaked <- mariadbDefault()
    NULL
  })
  invisible(gc())
}

test_that("a leaked connection warns at the start of the next call", {
  leak_msg <- "A connection from an earlier operation was garbage-collected without dbDisconnect(): call dbDisconnect() when finished working with a connection"
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)
  # Raise what earlier tests leaked, so that only our leak is pending
  suppressWarnings(dbGetQuery(conn, "SELECT 1"))

  # Used to terminate R: the warning became an error inside the destructor
  withr::with_options(list(warn = 2), leak_connection())

  expect_warning(res <- dbGetQuery(conn, "SELECT 1 AS a"), leak_msg, fixed = TRUE)
  expect_equal(res$a, 1)

  # Raised once
  expect_no_warning(dbGetQuery(conn, "SELECT 1 AS a"))
})

test_that("a leaked connection warns in dbConnect()", {
  conn <- mariadbDefault()
  suppressWarnings(dbGetQuery(conn, "SELECT 1"))
  dbDisconnect(conn)

  leak_connection()
  expect_warning(
    conn <- mariadbDefault(),
    "call dbDisconnect() when finished working with a connection",
    fixed = TRUE
  )
  dbDisconnect(conn)
})

test_that("a leak warning turned into an error leaves no result behind", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)
  suppressWarnings(dbGetQuery(conn, "SELECT 1"))

  leak_connection()
  withr::with_options(
    list(warn = 2),
    expect_error(
      dbGetQuery(conn, "SELECT 1 AS a"),
      "call dbDisconnect() when finished working with a connection",
      fixed = TRUE
    )
  )

  # No stray current result: nothing to cancel
  expect_no_warning(res <- dbGetQuery(conn, "SELECT 2 AS a"))
  expect_equal(res$a, 2)
})
