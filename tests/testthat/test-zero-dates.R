test_that("zero dates (DATE, DATETIME, TIMESTAMP) and partial zero dates (DATE, DATETIME) are returned as NA", {
  skip_on_cran()
  skip_if_no_server()

  con <- mariadb_default()
  on.exit(dbDisconnect(con))

  dbExecute(con, "SET sql_mode = ''")
  dbExecute(
    con,
    "CREATE TEMPORARY TABLE zero_dates (id INT, d DATE NULL, dt DATETIME NULL, ts TIMESTAMP NULL)"
  )
  dbExecute(
    con,
    "INSERT INTO zero_dates VALUES
      (1, '0000-00-00', '0000-00-00 00:00:00', '0000-00-00 00:00:00'),
      (2, '2020-00-00', '2020-00-00 00:00:00', NULL),
      (3, '2020-01-02', '2020-01-02 03:04:05', '2020-01-02 03:04:05'),
      (4, '0000-00-00', '0000-00-00 12:00:00', NULL)"
  )

  out <- dbGetQuery(con, "SELECT d, dt, ts FROM zero_dates ORDER BY id")

  expect_equal(is.na(out$d), c(TRUE, TRUE, FALSE, TRUE))
  expect_equal(is.na(out$dt), c(TRUE, TRUE, FALSE, TRUE))
  expect_equal(is.na(out$ts), c(TRUE, TRUE, FALSE, TRUE))
  expect_equal(out$d[3], as.Date("2020-01-02"))
  expect_equal(
    as.numeric(out$dt[3]),
    as.numeric(as.POSIXct("2020-01-02 03:04:05", tz = "UTC"))
  )
})
