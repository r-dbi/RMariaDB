# The type of a result column that is just a placeholder
# is known only after the parameters are bound (#604).
#
# MySQL servers differ from MariaDB servers (#638):
# an integer parameter gives a BIGINT column,
# and a NULL parameter leaves the type of the previous execution,
# a string at prepare time.

test_that("placeholder columns keep the type of the parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list("abc"))$x,
    "abc"
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(1.5))$x,
    1.5
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(as.Date("2024-03-15")))$x,
    as.Date("2024-03-15")
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(NA_character_))$x,
    NA_character_
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(NA_real_))$x,
    NA_real_
  )
})

test_that("placeholder columns with several parameter sets (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c("a", NA, "bcd")))$x,
    c("a", NA, "bcd")
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, "a")))$x,
    c(NA, "a")
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(1.5, NA, 2.5)))$x,
    c(1.5, NA, 2.5)
  )
  if (is_mariadb_server(con)) {
    expect_identical(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 1.5, 2.5)))$x,
      c(NA, 1.5, 2.5)
    )
  } else {
    # The NULL in the first set gives a string column
    expect_identical(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 1.5, 2.5)))$x,
      c(NA, "1.5", "2.5")
    )
    expect_identical(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 0.1, 2.5)))$x,
      c(NA, "0.1", "2.5")
    )
  }
  expect_identical(
    dbGetQuery(
      con,
      "SELECT ? AS x",
      params = list(as.Date(c("2024-03-15", NA)))
    )$x,
    as.Date(c("2024-03-15", NA))
  )
})

test_that("NULL in the first parameter set (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  if (is_mariadb_server(con)) {
    params <- list(blob::blob(NULL, as.raw(c(0, 255))))
    out <- dbGetQuery(con, "SELECT ? AS x", params = params)
    expect_identical(out$x, blob::blob(NULL, as.raw(c(0, 255))))
  } else {
    # MySQL types a blob parameter as a string in the connection's charset,
    # not as a binary string, also without a NULL in the first set.
    # The bytes come back as a string, so they must be valid UTF-8 here.
    # Other bytes give invalid strings or fail the fetch (#642).
    params <- list(blob::blob(as.raw(1:3)))
    out <- dbGetQuery(con, "SELECT ? AS x", params = params)
    expect_identical(out$x, "\001\002\003")

    params <- list(blob::blob(NULL, as.raw(1:3)))
    out <- dbGetQuery(con, "SELECT ? AS x", params = params)
    expect_identical(out$x, c(NA, "\001\002\003"))
  }
})

test_that("dbColumnInfo() after dbBind() shows the type of the parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  res <- dbSendQuery(con, "SELECT ? AS x")
  on.exit(dbClearResult(res), add = TRUE, after = FALSE)

  dbBind(res, list("abc"))
  expect_identical(dbColumnInfo(res)$type, "string")
  expect_identical(dbFetch(res)$x, "abc")

  dbBind(res, list(2.5))
  expect_identical(dbColumnInfo(res)$type, "double")
  expect_identical(dbFetch(res)$x, 2.5)
})

test_that("columns with a known type keep it after dbBind() (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # At prepare time, MariaDB reports DOUBLE for `? + 1`, MySQL reports BIGINT
  if (is_mariadb_server(con)) {
    expected <- function(x) x
  } else {
    expected <- bit64::as.integer64
  }

  expect_identical(
    dbGetQuery(con, "SELECT ? + 1 AS x", params = list(c(NA, 1L)))$x,
    expected(c(NA, 2))
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? + 1 AS x", params = list(c(1L, NA)))$x,
    expected(c(2, NA))
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? + 1 AS x", params = list(1:2))$x,
    expected(c(2, 3))
  )
})

test_that("a zero-length binary column stays a blob with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  out <- dbGetQuery(
    con,
    "SELECT CAST('' AS BINARY(0)) AS b, ? AS y",
    params = list(1L)
  )
  expect_s3_class(out$b, "blob")
  if (is_mariadb_server(con)) {
    expect_identical(out$y, 1L)
  } else {
    expect_identical(out$y, bit64::as.integer64(1))
  }
})

test_that("a NULL column stays integer with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  out <- dbGetQuery(con, "SELECT NULL AS n, ? AS y", params = list(1L))
  expect_identical(out$n, NA_integer_)
  if (is_mariadb_server(con)) {
    expect_identical(out$y, 1L)
  } else {
    expect_identical(out$y, bit64::as.integer64(1))
  }
})

test_that("a type change between parameter sets leaves the result usable (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # Before dbSendQuery(), another query would cancel the result
  mariadb <- is_mariadb_server(con)

  res <- dbSendQuery(con, "SELECT IF(?, ?, ?) AS x")
  on.exit(dbClearResult(res), add = TRUE, after = FALSE)

  dbBind(res, list(c(1L, 0L), c(1L, NA), c(NA, "a")))
  if (mariadb) {
    expect_error(dbFetch(res), "has type string for this set of parameters")
    expect_identical(dbFetch(res)$x, integer())
    expect_true(dbHasCompleted(res))

    dbBind(res, list(1L, 2L, NA_integer_))
    expect_identical(dbFetch(res)$x, 2L)
  } else {
    # Known limitation of MySQL servers, not the desired behavior:
    # the type of the first execution sticks,
    # and the server silently converts 'a' to 0.
    # The client cannot detect this.
    expect_identical(dbFetch(res)$x, bit64::as.integer64(c(1, 0)))
    expect_true(dbHasCompleted(res))

    dbBind(res, list(1L, 2L, NA_integer_))
    expect_identical(dbFetch(res)$x, bit64::as.integer64(2))
  }
})

test_that("an NA integer parameter in the first set keeps a column integer (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  sql <- "SELECT IF(?, ?, ?) AS x"
  params <- list(c(0L, 1L), c(NA, 5L), c(NA, NA_integer_))
  if (is_mariadb_server(con)) {
    out <- dbGetQuery(con, sql, params = params)
    expect_identical(out$x, c(NA, 5L))
  } else {
    # The NULL in the first set gives a string column
    out <- dbGetQuery(con, sql, params = params)
    expect_identical(out$x, c(NA, "5"))
  }
})

test_that("a NULL column stays integer with an NA integer parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  out <- dbGetQuery(
    con,
    "SELECT NULL AS n, ? AS y",
    params = list(NA_integer_)
  )
  expect_identical(out$n, NA_integer_)
  if (is_mariadb_server(con)) {
    expect_identical(out$y, NA_integer_)
  } else {
    expect_identical(out$y, NA_character_)
  }
})

test_that("string columns of a table stay character with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  dbExecute(
    con,
    paste(
      "CREATE TEMPORARY TABLE test_bind_604_str",
      "(id INTEGER, v VARCHAR(10), t TEXT, e ENUM('a', 'b'))"
    )
  )
  dbExecute(
    con,
    "INSERT INTO test_bind_604_str VALUES (1, 'x', 'y', 'a'), (2, NULL, NULL, NULL)"
  )

  out <- dbGetQuery(
    con,
    "SELECT v, t, e FROM test_bind_604_str WHERE id = ?",
    params = list(c(2L, 1L, 3L))
  )
  expect_identical(out$v, c(NA, "x"))
  expect_identical(out$t, c(NA, "y"))
  expect_identical(out$e, c(NA, "a"))
})
