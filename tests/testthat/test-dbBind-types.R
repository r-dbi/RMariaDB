# The type of a result column that is just a placeholder
# is known only after the parameters are bound (#604).
#
# MySQL servers type these columns differently (#638),
# see the "MySQL servers" section of ?dbBind.
# Most tests here run with MariaDB servers only.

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
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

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
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 1.5, 2.5)))$x,
    c(NA, 1.5, 2.5)
  )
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
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  params <- list(blob::blob(NULL, as.raw(c(0, 255))))
  out <- dbGetQuery(con, "SELECT ? AS x", params = params)
  expect_identical(out$x, blob::blob(NULL, as.raw(c(0, 255))))
})

test_that("dbColumnInfo() after dbBind() shows the type of the parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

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

  dbExecute(
    con,
    paste(
      "CREATE TEMPORARY TABLE test_bind_604_known",
      "(id INTEGER, d DOUBLE, i INTEGER, s VARCHAR(10), dt DATE)"
    )
  )
  dbExecute(
    con,
    paste(
      "INSERT INTO test_bind_604_known VALUES",
      "(1, NULL, NULL, NULL, NULL), (2, 1.5, 2, 'a', '2024-03-15')"
    )
  )

  # The first set binds NULL and selects nothing, the second a row of NULLs
  out <- dbGetQuery(
    con,
    "SELECT d, i, s, dt FROM test_bind_604_known WHERE id = ?",
    params = list(c(NA, 1L, 2L))
  )
  expect_identical(out$d, c(NA, 1.5))
  expect_identical(out$i, c(NA, 2L))
  expect_identical(out$s, c(NA, "a"))
  expect_identical(out$dt, as.Date(c(NA, "2024-03-15")))

  # The same with a NULL for a placeholder that is not in the result
  out <- dbGetQuery(
    con,
    "SELECT d, i, s, dt FROM test_bind_604_known WHERE ? IS NULL OR id = ? ORDER BY id",
    params = list(c(NA, 0L), c(NA, 2L))
  )
  expect_identical(out$d, c(NA, 1.5, 1.5))
  expect_identical(out$i, c(NA, 2L, 2L))
  expect_identical(out$s, c(NA, "a", "a"))
  expect_identical(out$dt, as.Date(c(NA, "2024-03-15", "2024-03-15")))
})

test_that("a zero-length binary column stays a blob with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  out <- dbGetQuery(
    con,
    "SELECT CAST('' AS BINARY(0)) AS b, ? AS y",
    params = list(1L)
  )
  expect_s3_class(out$b, "blob")
  expect_identical(out$y, 1L)
})

test_that("a NULL column stays integer with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  out <- dbGetQuery(con, "SELECT NULL AS n, ? AS y", params = list(1L))
  expect_identical(out$n, NA_integer_)
  expect_identical(out$y, 1L)
})

test_that("a type change between parameter sets leaves the result usable (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  res <- dbSendQuery(con, "SELECT IF(?, ?, ?) AS x")
  on.exit(dbClearResult(res), add = TRUE, after = FALSE)

  dbBind(res, list(c(1L, 0L), c(1L, NA), c(NA, "a")))
  expect_error(dbFetch(res), "has type string for this set of parameters")
  expect_identical(dbFetch(res)$x, integer())
  expect_true(dbHasCompleted(res))

  dbBind(res, list(1L, 2L, NA_integer_))
  expect_identical(dbFetch(res)$x, 2L)
})

test_that("an NA integer parameter in the first set keeps a column integer (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  sql <- "SELECT IF(?, ?, ?) AS x"
  params <- list(c(0L, 1L), c(NA, 5L), c(NA, NA_integer_))
  out <- dbGetQuery(con, sql, params = params)
  expect_identical(out$x, c(NA, 5L))
})

test_that("a NULL column stays integer with an NA integer parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_not(is_mariadb_server(con), "MariaDB servers only")

  out <- dbGetQuery(
    con,
    "SELECT NULL AS n, ? AS y",
    params = list(NA_integer_)
  )
  expect_identical(out$n, NA_integer_)
  expect_identical(out$y, NA_integer_)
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

test_that("a double or date placeholder is not read as an empty string (#638)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(1.5))$x,
    1.5
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(as.Date("2024-03-15")))$x,
    as.Date("2024-03-15")
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(1.5, NA, 2.5)))$x,
    c(1.5, NA, 2.5)
  )
})
