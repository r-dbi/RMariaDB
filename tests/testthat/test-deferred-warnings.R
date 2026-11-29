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
    withr::with_options(
      list(warn = 2),
      expect_error(dbFetch(rs), "Use dbExecute()", fixed = TRUE)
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
    "Invalid connection"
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

test_that("a leaked connection warns at top level, not in an unrelated call", {
  leak_msg <- "call dbDisconnect() when finished working with a connection"
  # Signal what earlier tests leaked, so that only our leak is queued
  invisible(gc())
  suppressWarnings(raise_toplevel_warnings())

  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  local({
    leaked <- mariadbDefault()
    NULL
  })
  # Used to terminate R: the warning became an error inside the destructor
  withr::with_options(list(warn = 2), invisible(gc()))

  # A healthy call is unaffected, even with warn = 2
  res <- withr::with_options(
    list(warn = 2),
    dbGetQuery(conn, "SELECT 1 AS a")
  )
  expect_equal(res$a, 1)

  # The task callback signals the warning after the top-level call
  expect_warning(raise_toplevel_warnings(), leak_msg, fixed = TRUE)
  expect_length(take_toplevel_warnings(), 0)
})

test_that(".onLoad() registers exactly one task callback", {
  name <- "RMariaDB_toplevel_warnings"
  on_load <- get(".onLoad", asNamespace("RMariaDB"))
  addTaskCallback(function(...) TRUE, name = "RMariaDB_test_dummy")
  on.exit(removeTaskCallback("RMariaDB_test_dummy"), add = TRUE)

  on_load("", "RMariaDB")
  on_load("", "RMariaDB")

  names <- getTaskCallbackNames()
  expect_equal(sum(names == name), 1L)
  expect_true("RMariaDB_test_dummy" %in% names)
})

test_that("dbConnect() raises queued leak warnings even without returning to top level", {
  leak_msg <- "call dbDisconnect() when finished working with a connection"
  invisible(gc())
  suppressWarnings(raise_toplevel_warnings())

  local({
    leaked <- mariadbDefault()
    NULL
  })
  invisible(gc())

  f <- function() {
    expect_warning(conn <- mariadbDefault(), leak_msg, fixed = TRUE)
    dbDisconnect(conn)
  }
  f()
  expect_length(take_toplevel_warnings(), 0)
})
