test_that("dbBind() rounds DATETIME(6) values to the nearest microsecond (#605)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_us_dt (i INTEGER, x DATETIME(6))")

  midnight <- as.POSIXct("2024-01-03", tz = "UTC")
  x <- c(
    as.POSIXct("2024-01-02 03:04:05.000001", tz = "UTC"),
    as.POSIXct("2024-01-02 03:04:05.999999", tz = "UTC"),
    # Rounds up into the next second, minute, hour, and day
    midnight - 4e-7,
    # Before 1970, the value is negative
    as.POSIXct("1969-12-31 23:59:59.000001", tz = "UTC"),
    as.POSIXct("1960-06-15 12:00:00.999999", tz = "UTC"),
    as.POSIXct("1970-01-01", tz = "UTC") - 4e-7
  )
  dbExecute(
    con,
    "INSERT INTO bind_us_dt VALUES (?, ?)",
    params = list(seq_along(x), x)
  )

  res <- dbGetQuery(
    con,
    "SELECT CAST(x AS CHAR) AS x FROM bind_us_dt ORDER BY i"
  )
  expect_equal(
    res$x,
    c(
      "2024-01-02 03:04:05.000001",
      "2024-01-02 03:04:05.999999",
      "2024-01-03 00:00:00.000000",
      "1969-12-31 23:59:59.000001",
      "1960-06-15 12:00:00.999999",
      "1970-01-01 00:00:00.000000"
    )
  )
})

test_that("dbBind() rounds TIME(6) values to the nearest microsecond (#605)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_us_time (i INTEGER, y TIME(6))")

  y <- hms::as_hms(c(
    1.000001,
    0.999999,
    # Rounds up into the next minute and hour
    59.9999996,
    3599.9999996,
    # Negative values
    -1.000001,
    -0.000001,
    -3599.9999996
  ))
  dbExecute(
    con,
    "INSERT INTO bind_us_time VALUES (?, ?)",
    params = list(seq_along(y), y)
  )

  res <- dbGetQuery(
    con,
    "SELECT CAST(y AS CHAR) AS y FROM bind_us_time ORDER BY i"
  )
  expect_equal(
    res$y,
    c(
      "00:00:01.000001",
      "00:00:00.999999",
      "00:01:00.000000",
      "01:00:00.000000",
      "-00:00:01.000001",
      "-00:00:00.000001",
      "-01:00:00.000000"
    )
  )
})

test_that("dbWriteTable() round-trips microseconds in DATETIME(6) and TIME(6) (#605)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  df <- data.frame(
    i = 1:4,
    x = as.POSIXct(
      c(
        "2024-01-02 03:04:05.000001",
        "2024-01-02 03:04:05.999999",
        "1969-12-31 23:59:59.000001",
        "1901-02-03 04:05:06.000001"
      ),
      tz = "UTC"
    ),
    y = hms::as_hms(c(1.000001, 0.999999, -1.000001, -25 * 3600 - 0.000001))
  )
  dbWriteTable(con, "bind_us_write", df, temporary = TRUE)

  res <- dbGetQuery(
    con,
    "SELECT CAST(x AS CHAR) AS x, CAST(y AS CHAR) AS y FROM bind_us_write ORDER BY i"
  )
  expect_equal(
    res$x,
    c(
      "2024-01-02 03:04:05.000001",
      "2024-01-02 03:04:05.999999",
      "1969-12-31 23:59:59.000001",
      "1901-02-03 04:05:06.000001"
    )
  )
  expect_equal(
    res$y,
    c(
      "00:00:01.000001",
      "00:00:00.999999",
      "-00:00:01.000001",
      "-25:00:00.000001"
    )
  )

  back <- dbReadTable(con, "bind_us_write")
  back <- back[order(back$i), ]
  expect_equal(round(as.numeric(back$x) * 1e6), round(as.numeric(df$x) * 1e6))
  expect_equal(round(as.numeric(back$y) * 1e6), round(as.numeric(df$y) * 1e6))
})

test_that("dbBind() keeps TIME values of 256 hours or more (#609)", {
  skip_on_cran()
  con <- tryCatch(
    mariadb_default(timezone = "UTC"),
    error = function(e) skip("No default MariaDB database")
  )
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE bind_time_hours (i INTEGER, y TIME(6))")

  y <- hms::hms(
    hours = c(255, 256, 300, 838, -255, -256, -300, -838, -24),
    minutes = c(0, 0, 0, 59, 0, 0, 0, -59, 0),
    seconds = c(0, 0, 0, 59.999999, 0, 0, 0, -59.999999, 0)
  )
  dbExecute(
    con,
    "INSERT INTO bind_time_hours VALUES (?, ?)",
    params = list(seq_along(y), y)
  )

  res <- dbGetQuery(
    con,
    "SELECT CAST(y AS CHAR) AS y FROM bind_time_hours ORDER BY i"
  )
  expect_equal(
    res$y,
    c(
      "255:00:00.000000",
      "256:00:00.000000",
      "300:00:00.000000",
      "838:59:59.999999",
      "-255:00:00.000000",
      "-256:00:00.000000",
      "-300:00:00.000000",
      "-838:59:59.999999",
      "-24:00:00.000000"
    )
  )
})
