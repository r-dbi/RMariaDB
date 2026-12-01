test_that("INT UNSIGNED is returned as numeric over its full range (#412)", {
  skip_on_cran()
  skip_if_no_server()

  con <- mariadb_default()
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE uint32 (id INT, x INT UNSIGNED NULL)")
  dbExecute(
    con,
    "INSERT INTO uint32 VALUES (1, 0), (2, 2147483647), (3, 2147483648), (4, 4294967295), (5, NULL)"
  )

  res <- dbSendQuery(con, "SELECT x FROM uint32 ORDER BY id")
  on.exit(dbClearResult(res), add = TRUE, after = FALSE)
  expect_equal(dbColumnInfo(res)$type, "double")
  out <- dbFetch(res)

  expect_identical(out$x, c(0, 2147483647, 2147483648, 4294967295, NA))
  expect_true(is.numeric(out$x))
  expect_false(is.integer(out$x))
})

test_that("signed INT is still returned as integer", {
  skip_on_cran()
  skip_if_no_server()

  con <- mariadb_default()
  on.exit(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE int32 (id INT, x INT NULL)")
  dbExecute(
    con,
    "INSERT INTO int32 VALUES (1, -2147483648), (2, -1), (3, 0), (4, 2147483647), (5, NULL)"
  )

  out <- dbGetQuery(con, "SELECT x FROM int32 ORDER BY id")

  # -2147483648 is NA_integer_ in R
  expect_identical(out$x, c(NA, -1L, 0L, 2147483647L, NA))
})

test_that("smaller unsigned integer types are still returned as integer", {
  skip_on_cran()
  skip_if_no_server()

  con <- mariadb_default()
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE small_uint (t TINYINT UNSIGNED, s SMALLINT UNSIGNED, m MEDIUMINT UNSIGNED)"
  )
  dbExecute(con, "INSERT INTO small_uint VALUES (255, 65535, 16777215)")

  out <- dbGetQuery(con, "SELECT t, s, m FROM small_uint")

  expect_identical(out$t, 255L)
  expect_identical(out$s, 65535L)
  expect_identical(out$m, 16777215L)
})
