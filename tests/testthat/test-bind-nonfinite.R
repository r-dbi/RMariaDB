test_that("dbBind() fails on times that can't be represented (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE bind_out_of_range (ts DATETIME(6), tm TIME(6), d DATE)"
  )

  expect_error(
    dbExecute(
      con,
      "INSERT INTO bind_out_of_range VALUES (?, ?, ?)",
      params = list(
        .POSIXct(c(1e13, -1e13, 0), tz = "UTC"),
        hms::hms(c(1e13, 0, 0)),
        as.Date(c(0, 0, 0))
      )
    ),
    "Can't represent 3 time value.* #1, #2"
  )
  expect_error(
    dbExecute(
      con,
      "INSERT INTO bind_out_of_range VALUES (?, ?, ?)",
      params = list(.POSIXct(0, tz = "UTC"), hms::hms(0), as.Date(1e13))
    ),
    "Can't represent 1 time value.* #3"
  )

  res <- dbGetQuery(con, "SELECT COUNT(*) AS n FROM bind_out_of_range")
  expect_equal(as.integer(res$n), 0L)
})

test_that("sqlData() fails on times that can't be represented (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2)
  df$ts <- .POSIXct(c(1e13, 0), tz = "UTC")
  expect_error(sqlData(con, df), "Can't represent 1 time value.* `ts`")
})

test_that("sqlData() fails on infinite times (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2)
  df$d <- as.Date(c(-Inf, 0))
  expect_error(sqlData(con, df), "Can't represent 1 infinite time value.* `d`")
})

test_that("dbBind() fails on infinite times (#613)", {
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

  expect_error(
    dbExecute(
      con,
      "INSERT INTO bind_inf VALUES (?, ?, ?)",
      params = list(
        .POSIXct(c(Inf, -Inf), tz = "UTC"),
        hms::hms(c(Inf, 0)),
        as.Date(c(0, -Inf))
      )
    ),
    "Can't represent 4 infinite time value.* #1, #2, #3"
  )
  expect_error(
    dbExecute(
      con,
      "INSERT INTO bind_inf VALUES (?, ?, ?)",
      params = list(
        .POSIXct(0, tz = "UTC"),
        as.difftime(-Inf, units = "mins"),
        as.Date(0)
      )
    ),
    "Can't represent 1 infinite time value.* #2"
  )

  res <- dbGetQuery(con, "SELECT COUNT(*) AS n FROM bind_inf")
  expect_equal(as.integer(res$n), 0L)
})

test_that("dbBind() binds missing times as NULL without a warning (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE bind_na (ts DATETIME(6), tm TIME(6), d DATE)"
  )

  expect_no_warning(
    dbExecute(
      con,
      "INSERT INTO bind_na VALUES (?, ?, ?)",
      params = list(
        .POSIXct(c(NA, NaN), tz = "UTC"),
        hms::hms(c(NA, NaN)),
        as.Date(c(NA, NaN))
      )
    )
  )

  res <- dbGetQuery(
    con,
    "SELECT COUNT(*) AS n FROM bind_na WHERE ts IS NULL AND tm IS NULL AND d IS NULL"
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
  tm <- as.difftime(c(1, NA), units = "mins")
  dbExecute(con, "INSERT INTO bind_mins VALUES (?, ?)", params = list(1:2, tm))
  res <- dbGetQuery(con, "SELECT CAST(tm AS CHAR) AS tm FROM bind_mins ORDER BY i")
  expect_equal(res$tm, c("00:01:00.000000", NA))

  expect_error(
    dbExecute(
      con,
      "INSERT INTO bind_mins VALUES (?, ?)",
      params = list(3L, as.difftime(1e12, units = "mins"))
    ),
    "Can't represent 1 time value"
  )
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

test_that("dbWriteTable() with load_data_local_infile fails on infinite times (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2)
  df$ts <- .POSIXct(c(Inf, 0), tz = "UTC")
  df$tm <- hms::hms(c(-Inf, 0))
  df$d <- as.Date(c(0, Inf))
  df$dt <- as.difftime(c(-Inf, 1), units = "mins")

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE bind_infile_inf (i INTEGER, ts DATETIME(6), tm TIME(6), d DATE, dt TIME(6))"
  )
  expect_error(
    dbWriteTable(con, "bind_infile_inf", df, append = TRUE),
    "Can't represent 4 infinite time value.* `ts`, `tm`, `d`, `dt`"
  )

  res <- dbGetQuery(con, "SELECT COUNT(*) AS n FROM bind_infile_inf")
  expect_equal(as.integer(res$n), 0L)
})

test_that("dbWriteTable() with load_data_local_infile writes missing times as NULL (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:3)
  df$ts <- .POSIXct(c(NA, NaN, 0), tz = "UTC")
  df$tm <- hms::hms(c(NA, NaN, 0))
  df$d <- as.Date(c(NA, NaN, 0))
  df$dt <- as.difftime(c(NA, NaN, 1), units = "mins")

  expect_no_warning(
    dbWriteTable(con, "bind_infile_write", df, temporary = TRUE, field.types = c(
      i = "INTEGER", ts = "DATETIME(6)", tm = "TIME(6)", d = "DATE", dt = "TIME(6)"
    ))
  )

  res <- dbGetQuery(
    con,
    paste(
      "SELECT CAST(ts AS CHAR) AS ts, CAST(tm AS CHAR) AS tm,",
      "CAST(d AS CHAR) AS d, CAST(dt AS CHAR) AS dt",
      "FROM bind_infile_write ORDER BY i"
    )
  )
  expect_equal(res$ts, c(NA, NA, "1970-01-01 00:00:00.000000"))
  expect_equal(res$tm, c(NA, NA, "00:00:00.000000"))
  expect_equal(res$d, c(NA, NA, "1970-01-01"))
  expect_equal(res$dt, c(NA, NA, "00:01:00.000000"))
})

test_that("dbWriteTable() with load_data_local_infile fails on times that can't be represented (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2)
  df$ts <- .POSIXct(c(1e13, 0), tz = "UTC")
  df$tm <- hms::hms(c(-1e13, 0))
  df$d <- as.Date(c(1e13, 0))
  df$dt <- as.difftime(c(1e12, 1), units = "mins")

  expect_error(
    dbWriteTable(con, "bind_infile_fail", df, temporary = TRUE, field.types = c(
      i = "INTEGER", ts = "DATETIME(6)", tm = "TIME(6)", d = "DATE", dt = "TIME(6)"
    )),
    "Can't represent 4 time value.* `ts`, `tm`, `d`, `dt`"
  )
})

test_that("dbAppendTable() with load_data_local_infile fails on times that can't be represented (#613)", {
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
  expect_error(
    dbAppendTable(con, "bind_infile_append", df),
    "Can't represent 3 infinite time value.* `ts`, `tm`, `d`"
  )

  res <- dbGetQuery(con, "SELECT COUNT(*) AS n FROM bind_infile_append")
  expect_equal(as.integer(res$n), 0L)
})

test_that("dbWriteTable() with load_data_local_infile handles POSIXlt non-finite times (#613)", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2)
  df$ts <- as.POSIXlt(.POSIXct(c(Inf, 0), tz = "UTC"))
  expect_error(
    dbWriteTable(con, "bind_infile_lt_inf", df, temporary = TRUE, field.types = c(
      i = "INTEGER", ts = "DATETIME(6)"
    )),
    "Can't represent 1 infinite time value.* `ts`"
  )

  df$ts <- as.POSIXlt(.POSIXct(c(NA, 0), tz = "UTC"))
  expect_no_warning(
    dbWriteTable(con, "bind_infile_lt", df, temporary = TRUE, field.types = c(
      i = "INTEGER", ts = "DATETIME(6)"
    ))
  )
  res <- dbGetQuery(con, "SELECT CAST(ts AS CHAR) AS ts FROM bind_infile_lt ORDER BY i")
  expect_equal(res$ts, c(NA, "1970-01-01 00:00:00.000000"))
})

test_that("dbBind() fails on infinite numbers", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_num_inf (i INTEGER, x DOUBLE)")

  expect_error(
    dbExecute(
      con,
      "INSERT INTO bind_num_inf VALUES (?, ?)",
      params = list(1:3, c(Inf, 0, -Inf))
    ),
    "Can't represent 2 infinite numeric value.* #2"
  )

  res <- dbGetQuery(con, "SELECT COUNT(*) AS n FROM bind_num_inf")
  expect_equal(as.integer(res$n), 0L)
})

test_that("dbBind() binds NaN and NA numbers as NULL", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_num_na (i INTEGER, x DOUBLE)")
  dbExecute(
    con,
    "INSERT INTO bind_num_na VALUES (?, ?)",
    params = list(1:3, c(NaN, NA, 1.5))
  )

  res <- dbGetQuery(con, "SELECT x FROM bind_num_na ORDER BY i")
  expect_equal(res$x, c(NA, NA, 1.5))
})

test_that("sqlData() fails on infinite numbers", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:2, x = c(-Inf, 0))
  expect_error(sqlData(con, df), "Can't represent 1 infinite numeric value.* `x`")
})

test_that("dbAppendTable() with load_data_local_infile fails on infinite numbers", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_infile_num (i INTEGER, x DOUBLE, y DOUBLE)")
  df <- data.frame(i = 1:2, x = c(Inf, 0), y = c(0, -Inf))
  expect_error(
    dbAppendTable(con, "bind_infile_num", df),
    "Can't represent 2 infinite numeric value.* `x`, `y`"
  )

  res <- dbGetQuery(con, "SELECT COUNT(*) AS n FROM bind_infile_num")
  expect_equal(as.integer(res$n), 0L)
})

test_that("dbWriteTable() with load_data_local_infile writes NaN and NA numbers as NULL", {
  skip_on_cran()
  con <- infile_connection()
  on.exit(dbDisconnect(con))

  df <- data.frame(i = 1:3, x = c(NaN, NA, 1.5))
  dbWriteTable(con, "bind_infile_num_na", df, temporary = TRUE)

  res <- dbGetQuery(con, "SELECT x FROM bind_infile_num_na ORDER BY i")
  expect_equal(res$x, c(NA, NA, 1.5))
})

test_that("dbWriteTable(overwrite = TRUE) keeps the old table on bad times and numbers (#613)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con), add = TRUE)

  name <- "bind_overwrite_keep"
  old <- data.frame(a = 1:3, b = c("x", "y", "z"))
  dbWriteTable(con, name, old, overwrite = TRUE)
  on.exit(dbRemoveTable(con, name, fail_if_missing = FALSE), add = TRUE, after = FALSE)

  bad_time <- data.frame(ts = .POSIXct(c(0, 1e13), tz = "UTC"))
  expect_error(dbWriteTable(con, name, bad_time, overwrite = TRUE))
  expect_equal(dbReadTable(con, name), old)

  bad_number <- data.frame(x = c(1, Inf))
  expect_error(dbWriteTable(con, name, bad_number, overwrite = TRUE), "infinite numeric")
  expect_equal(dbReadTable(con, name), old)
})
