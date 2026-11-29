# The type of a result column that is just a placeholder
# is known only after the parameters are bound (#604).
#
# MySQL servers type some of these columns differently (#638),
# see the "MySQL servers" section of ?dbBind.
# Tests of those cases skip on MySQL.

test_that("placeholder columns keep the type of the parameter (#604, #638)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list("abc"))$x,
    "abc"
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(1.5))$x,
    1.5
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(0.1))$x,
    0.1
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(-2.2250738585072014e-308))$x,
    -2.2250738585072014e-308
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(as.Date("2024-03-15")))$x,
    as.Date("2024-03-15")
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(strrep("x", 300)))$x,
    strrep("x", 300)
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(NA_character_))$x,
    NA_character_
  )
})

test_that("integer placeholder columns stay integer (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_mysql_server(con, "MySQL server: integer placeholders are BIGINT")

  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(42L))$x,
    42L
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 42L)))$x,
    c(NA, 42L)
  )
})

test_that("blob placeholder columns stay blobs (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_mysql_server(con, "MySQL server: blob placeholders are strings")

  params <- list(blob::blob(as.raw(c(0, 255))))
  out <- dbGetQuery(con, "SELECT ? AS x", params = params)
  expect_identical(out$x, blob::blob(as.raw(c(0, 255))))

  params <- list(blob::blob(NULL, as.raw(1:3)))
  out <- dbGetQuery(con, "SELECT ? AS x", params = params)
  expect_identical(out$x, blob::blob(NULL, as.raw(1:3)))
})

test_that("placeholder columns with several parameter sets (#604, #638)", {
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
  expect_identical(
    dbGetQuery(
      con,
      "SELECT ? AS x",
      params = list(as.Date(c("2024-03-15", NA)))
    )$x,
    as.Date(c("2024-03-15", NA))
  )
})

test_that("a leading NA keeps the type of the parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_mysql_server(con, "MySQL server: NULL gives no type")

  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(NA_real_))$x,
    NA_real_
  )
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 1.5, 2.5)))$x,
    c(NA, 1.5, 2.5)
  )
  expect_identical(
    dbGetQuery(
      con,
      "SELECT ? AS x",
      params = list(as.Date(c(NA, "2024-03-15")))
    )$x,
    as.Date(c(NA, "2024-03-15"))
  )
})

test_that("dbBind() with a parameter of another type changes the column type (#604, #638)", {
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

  dbBind(res, list("abc"))
  expect_identical(dbColumnInfo(res)$type, "string")
  expect_identical(dbFetch(res)$x, "abc")

  # Without fetching the rows of the previous binding
  dbBind(res, list(1.5))
  dbBind(res, list("def"))
  expect_identical(dbFetch(res)$x, "def")

  # An NA keeps the type of the previous binding
  dbBind(res, list(NA_character_))
  expect_identical(dbFetch(res)$x, NA_character_)
  dbBind(res, list(0.1))
  expect_identical(dbFetch(res)$x, 0.1)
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
})

test_that("an NA in an expression over a parameter is not a type change (#604, #638)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # A NULL parameter can give an expression another type than a value,
  # with a MariaDB server INT instead of BIGINT for `? + 1`.
  # The values are compared as numbers:
  # a MariaDB server types `? + 1` as DOUBLE if the first set has an NA,
  # as BIGINT otherwise, and a MySQL server always as BIGINT.
  expect_equal(
    as.numeric(dbGetQuery(con, "SELECT ? + 1 AS x", params = list(c(NA, 1L)))$x),
    c(NA, 2)
  )
  expect_equal(
    as.numeric(dbGetQuery(con, "SELECT ? + 1 AS x", params = list(c(1L, NA)))$x),
    c(2, NA)
  )
  expect_equal(
    as.numeric(dbGetQuery(con, "SELECT ? + 1 AS x", params = list(1:2))$x),
    c(2, 3)
  )
  expect_equal(
    as.numeric(dbGetQuery(con, "SELECT ABS(?) AS x", params = list(c(-1L, NA)))$x),
    c(1, NA)
  )
  expect_identical(
    dbGetQuery(con, "SELECT UPPER(?) AS x", params = list(c("ab", NA)))$x,
    c("AB", NA)
  )
  # A MariaDB server types UPPER(?) as a blob at prepare time,
  # which the column keeps if the first set has an NA
  out <- dbGetQuery(con, "SELECT UPPER(?) AS x", params = list(c(NA, "ab")))$x
  if (inherits(out, "blob")) {
    out <- vapply(out, function(x) if (is.null(x)) NA_character_ else rawToChar(x), "")
  }
  expect_identical(out, c(NA, "AB"))
})

test_that("a leading NA in a placeholder column (#604, #638)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  v <- dbGetQuery(con, "SELECT VERSION() AS v")$v
  if (grepl("mariadb", v, ignore.case = TRUE)) {
    expect_identical(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 0.1, 2.5)))$x,
      c(NA, 0.1, 2.5)
    )
    expect_identical(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 1L, 2L)))$x,
      c(NA, 1L, 2L)
    )
  } else {
    # A MySQL server types the column as a string for a NULL parameter,
    # see the "MySQL servers" section of ?dbBind
    expect_error(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 0.1, 2.5))),
      "^Column `x` has type double for this set of parameters, but string for the first one[.]"
    )
    expect_error(
      dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, 1L, 2L))),
      "^Column `x` has type integer64 for this set of parameters, but string for the first one[.]"
    )
  }
  expect_identical(
    dbGetQuery(con, "SELECT ? AS x", params = list(c(NA, "a")))$x,
    c(NA, "a")
  )
})

test_that("a zero-length binary column stays a blob with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  out <- dbGetQuery(
    con,
    "SELECT CAST('' AS BINARY(0)) AS b, ? AS y",
    params = list(1.5)
  )
  expect_s3_class(out$b, "blob")
  expect_identical(out$y, 1.5)
})

test_that("a NULL column stays integer with parameters (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  out <- dbGetQuery(con, "SELECT NULL AS n, ? AS y", params = list(1.5))
  expect_identical(out$n, NA_integer_)
  expect_identical(out$y, 1.5)
})

test_that("a type change between parameter sets leaves the result usable (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_mysql_server(con, "MySQL server: IF() is typed from both branches")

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
  skip_if_mysql_server(con, "MySQL server: IF() is typed from both branches")

  out <- dbGetQuery(
    con,
    "SELECT IF(?, ?, ?) AS x",
    params = list(c(0L, 1L), c(NA, 5L), c(NA, NA_integer_))
  )
  expect_identical(out$x, c(NA, 5L))
})

test_that("a NULL column stays integer with an NA integer parameter (#604)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))
  skip_if_mysql_server(con, "MySQL server: NULL gives no type")

  out <- dbGetQuery(
    con,
    "SELECT NULL AS n, ? AS y",
    params = list(NA_integer_)
  )
  expect_identical(out$n, NA_integer_)
  expect_identical(out$y, NA_integer_)
})
