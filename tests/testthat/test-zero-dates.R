test_that("zero dates (DATE, DATETIME, TIMESTAMP) and partial zero dates (DATE, DATETIME) are returned as NA", {
  skip_on_cran()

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

test_that("zero dates are NA via element access and after materialization", {
  skip_on_cran()
  skip_if(getRversion() < "3.6.0")

  con <- mariadb_default()
  on.exit(dbDisconnect(con))

  dbExecute(con, "SET sql_mode = ''")
  dbExecute(con, "CREATE TEMPORARY TABLE zero_dates_altrep (id INT, d DATE NULL, dt DATETIME NULL)")
  dbExecute(
    con,
    "INSERT INTO zero_dates_altrep VALUES
      (1, '0000-00-00', '0000-00-00 00:00:00'),
      (2, '2020-01-02', '2020-01-02 03:04:05')"
  )

  # The columns as the fetch returns them,
  # before dbFetch() converts the time zone of DATETIME columns
  res <- dbSendQuery(con, "SELECT d, dt FROM zero_dates_altrep ORDER BY id")
  out <- result_fetch(res@ptr, n = -1)
  dbClearResult(res)

  for (x in out) {
    expect_identical(altrep_class_(x), "mariadb_altreal")

    # Element access reads from the chunk without materializing
    expect_true(is.na(x[[1]]))
    expect_false(is.na(x[[2]]))
    expect_false(altrep_is_materialized_(x))

    altrep_materialize_(x)
    expect_true(altrep_is_materialized_(x))
    expect_identical(is.na(x), c(TRUE, FALSE))
  }
})
