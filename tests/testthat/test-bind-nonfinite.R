test_that("dbBind() binds non-finite and out-of-range times as NULL (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE bind_nonfinite (i INTEGER, ts DATETIME(6), tm TIME(6), d DATE)"
  )

  ts <- .POSIXct(c(Inf, -Inf, 1e13, -1e13, 0), tz = "UTC")
  tm <- hms::hms(c(Inf, -Inf, 1e13, -1e13, 0))
  d <- as.Date(c(Inf, -Inf, 1e13, -1e13, 0))
  expect_warning(
    dbExecute(
      con,
      "INSERT INTO bind_nonfinite VALUES (?, ?, ?, ?)",
      params = list(1:5, ts, tm, d)
    ),
    "6 time value"
  )

  res <- dbGetQuery(
    con,
    paste(
      "SELECT CAST(ts AS CHAR) AS ts, CAST(tm AS CHAR) AS tm, CAST(d AS CHAR) AS d",
      "FROM bind_nonfinite ORDER BY i"
    )
  )
  expect_equal(res$ts, c(NA, NA, NA, NA, "1970-01-01 00:00:00.000000"))
  expect_equal(res$tm, c(NA, NA, NA, NA, "00:00:00.000000"))
  expect_equal(res$d, c(NA, NA, NA, NA, "1970-01-01"))
})

test_that("dbBind() binds non-finite times as NULL without a warning (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE bind_inf (ts DATETIME(6), tm TIME(6), d DATE)"
  )

  expect_no_warning(
    dbExecute(
      con,
      "INSERT INTO bind_inf VALUES (?, ?, ?)",
      params = list(
        .POSIXct(c(Inf, -Inf), tz = "UTC"),
        hms::hms(c(Inf, -Inf)),
        as.Date(c(Inf, -Inf))
      )
    )
  )

  res <- dbGetQuery(
    con,
    "SELECT COUNT(*) AS n FROM bind_inf WHERE ts IS NULL AND tm IS NULL AND d IS NULL"
  )
  expect_equal(as.integer(res$n), 2L)
})
