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

test_that("dbBind() uses seconds for the difftime threshold (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_mins (i INTEGER, tm TIME(6))")
  tm <- as.difftime(c(1, 1e12, Inf), units = "mins")
  expect_warning(
    dbExecute(con, "INSERT INTO bind_mins VALUES (?, ?)", params = list(1:3, tm)),
    "1 time value"
  )
  res <- dbGetQuery(con, "SELECT CAST(tm AS CHAR) AS tm FROM bind_mins ORDER BY i")
  expect_equal(res$tm, c("00:01:00.000000", NA, NA))
})

infile_connection <- function() {
  skip_if_not_installed("readr")
  con <- tryCatch(
    mariadb_default(timezone = "UTC", load_data_local_infile = TRUE),
    error = function(e) skip("No default MariaDB database")
  )
  if (!isTRUE(con@load_data_local_infile)) {
    dbDisconnect(con)
    skip("LOAD DATA LOCAL INFILE not enabled")
  }
  con
}

test_that("dbWriteTable() with load_data_local_infile writes non-finite times as NULL (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:5)
  df$ts <- .POSIXct(c(Inf, -Inf, 1e13, -1e13, 0), tz = "UTC")
  df$tm <- hms::hms(c(Inf, -Inf, 1e13, -1e13, 0))
  df$d <- as.Date(c(Inf, -Inf, 1e13, -1e13, 0))
  df$dt <- as.difftime(c(Inf, -Inf, 1e12, -1e12, 1), units = "mins")

  expect_warning(
    dbWriteTable(con, "bind_infile_write", df, temporary = TRUE, field.types = c(
      i = "INTEGER", ts = "DATETIME(6)", tm = "TIME(6)", d = "DATE", dt = "TIME(6)"
    )),
    "8 time value"
  )

  res <- dbGetQuery(
    con,
    paste(
      "SELECT CAST(ts AS CHAR) AS ts, CAST(tm AS CHAR) AS tm,",
      "CAST(d AS CHAR) AS d, CAST(dt AS CHAR) AS dt",
      "FROM bind_infile_write ORDER BY i"
    )
  )
  expect_equal(res$ts, c(NA, NA, NA, NA, "1970-01-01 00:00:00.000000"))
  expect_equal(res$tm, c(NA, NA, NA, NA, "00:00:00.000000"))
  expect_equal(res$d, c(NA, NA, NA, NA, "1970-01-01"))
  expect_equal(res$dt, c(NA, NA, NA, NA, "00:01:00.000000"))
})

test_that("dbAppendTable() with load_data_local_infile writes non-finite times as NULL (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE bind_infile_append (i INTEGER, ts DATETIME(6), tm TIME(6), d DATE)"
  )
  df <- data.frame(i = 1:3)
  df$ts <- .POSIXct(c(Inf, 1e13, 0), tz = "UTC")
  df$tm <- hms::hms(c(-Inf, 1e13, 0))
  df$d <- as.Date(c(Inf, 1e13, 0))
  expect_warning(dbAppendTable(con, "bind_infile_append", df), "3 time value")

  res <- dbGetQuery(
    con,
    paste(
      "SELECT CAST(ts AS CHAR) AS ts, CAST(tm AS CHAR) AS tm, CAST(d AS CHAR) AS d",
      "FROM bind_infile_append ORDER BY i"
    )
  )
  expect_equal(res$ts, c(NA, NA, "1970-01-01 00:00:00.000000"))
  expect_equal(res$tm, c(NA, NA, "00:00:00.000000"))
  expect_equal(res$d, c(NA, NA, "1970-01-01"))
})

test_that("dbWriteTable() with load_data_local_infile handles POSIXlt non-finite times (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2)
  df$ts <- as.POSIXlt(.POSIXct(c(Inf, 0), tz = "UTC"))

  expect_warning(
    dbWriteTable(con, "bind_infile_lt", df, temporary = TRUE, field.types = c(
      i = "INTEGER", ts = "DATETIME(6)"
    )),
    NA
  )
  res <- dbGetQuery(con, "SELECT CAST(ts AS CHAR) AS ts FROM bind_infile_lt ORDER BY i")
  expect_equal(res$ts, c(NA, "1970-01-01 00:00:00.000000"))
})
