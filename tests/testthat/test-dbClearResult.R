test_that("dbClearResult() from a warning handler during dbFetch() fails cleanly (#601)", {
  conn <- mariadbDefault()
  on.exit(dbDisconnect(conn), add = TRUE)

  for (immediate in c(FALSE, TRUE)) {
    rs <- dbSendStatement(conn, "SET @a = 1", immediate = immediate)
    cleared <- NULL
    res <- withCallingHandlers(
      dbFetch(rs),
      warning = function(w) {
        cleared <<- tryCatch(dbClearResult(rs), error = conditionMessage)
        invokeRestart("muffleWarning")
      }
    )

    expect_match(cleared, "while one of its fetches or binds is running")
    expect_equal(nrow(res), 0L)
    expect_true(dbIsValid(rs))
    dbClearResult(rs)
    expect_false(dbIsValid(rs))
  }
})
