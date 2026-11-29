test_that("unsigned TINYINT, SMALLINT, MEDIUMINT and YEAR are integer", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    paste(
      "CREATE TEMPORARY TABLE test_fetch_small_unsigned",
      "(id INT, ti TINYINT UNSIGNED, si SMALLINT UNSIGNED, mi MEDIUMINT UNSIGNED, y YEAR)"
    )
  )
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_small_unsigned VALUES",
      "(1, 255, 65535, 16777215, 2155), (2, 0, 0, 0, 1901), (3, NULL, NULL, NULL, NULL)"
    )
  )

  out <- dbGetQuery(con, "SELECT ti, si, mi, y FROM test_fetch_small_unsigned ORDER BY id")

  expect_identical(out$ti, c(255L, 0L, NA))
  expect_identical(out$si, c(65535L, 0L, NA))
  expect_identical(out$mi, c(16777215L, 0L, NA))
  expect_identical(out$y, c(2155L, 1901L, NA))
})

test_that("INT UNSIGNED is an exact double (#132, #412)", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_int_unsigned (id INT, i INT UNSIGNED)")
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_int_unsigned VALUES",
      "(1, 0), (2, 2147483647), (3, 2147483648), (4, 4294967295), (5, NULL)"
    )
  )

  out <- dbGetQuery(con, "SELECT i FROM test_fetch_int_unsigned ORDER BY id")

  expect_identical(out$i, c(0, 2147483647, 2147483648, 4294967295, NA))
  expect_identical(altrep_class_(out$i), "mariadb_altreal")
})

test_that("BIGINT UNSIGNED is mariadb_uint64 with exact values (#593)", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  values <- c(
    "0", "2147483648", "4294967295", "9007199254740992", "9007199254740993",
    "9223372036854775807", "9223372036854775808", "18446744073709551615"
  )
  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_uint64 (id INT, x BIGINT UNSIGNED)")
  dbExecute(
    con,
    paste0(
      "INSERT INTO test_fetch_uint64 VALUES ",
      paste0("(", seq_along(values), ", ", values, ")", collapse = ", "),
      ", (9, NULL)"
    )
  )

  x <- dbGetQuery(con, "SELECT x FROM test_fetch_uint64 ORDER BY id")$x

  expect_s3_class(x, c("mariadb_uint64", "numeric"), exact = TRUE)
  expect_identical(altrep_class_(x), "mariadb_altreal")
  # The doubles are rounded beyond 2^53
  expect_identical(unclass(x), c(as.numeric(values), NA))

  expect_identical(as.character(x), c(values, NA))
  expect_identical(format(x), format(c(values, "NA"), justify = "right"))
  expect_output(print(x), "18446744073709551615", fixed = TRUE)

  expect_warning(
    x64 <- bit64::as.integer64(x),
    "2 value(s) of 2^63 or above",
    fixed = TRUE
  )
  expect_identical(x64, bit64::as.integer64(c(values[1:6], NA, NA, NA)))

  # Methods still read the storage after the column is materialized
  altrep_materialize_(x)
  expect_true(altrep_is_materialized_(x))
  expect_identical(as.character(x), c(values, NA))

  # Arithmetic returns plain doubles
  expect_identical(x + 0, c(as.numeric(values), NA))
  expect_identical(as.character(x), c(values, NA))
})

test_that("subsetting mariadb_uint64 keeps the exact values", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  values <- c("18446744073709551615", "9007199254740993", NA, "9223372036854775808")
  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_uint64_subset (id INT, x BIGINT UNSIGNED)")
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_uint64_subset VALUES",
      "(1, 18446744073709551615), (2, 9007199254740993), (3, NULL), (4, 9223372036854775808)"
    )
  )

  out <- dbGetQuery(con, "SELECT id, x FROM test_fetch_uint64_subset ORDER BY id")
  x <- out$x

  expect_s3_class(x[2:3], "mariadb_uint64")
  expect_identical(as.character(x[2:3]), values[2:3])
  expect_identical(as.character(x[2:3][1]), values[2])
  expect_identical(as.character(x[-1]), values[-1])
  expect_identical(as.character(x[c(4, NA, 10)]), c(values[4], NA, NA))
  expect_identical(as.character(x[x > 1e16]), c(values[1], NA, values[4]))
  expect_identical(as.character(head(x, 2)), values[1:2])
  expect_identical(as.character(rev(x)), rev(values))
  expect_identical(as.character(out[2:3, ]$x), values[2:3])
  expect_identical(as.character(x[0]), character())
  expect_identical(
    bit64::as.integer64(x[2]),
    bit64::as.integer64("9007199254740993")
  )

  # Modifying a copy leaves the original exact,
  # the copy uses its doubles for the modified elements only
  y <- x
  y[1] <- 5
  expect_identical(as.character(y), c("5", values[-1]))
  expect_identical(as.character(x), values)
})

test_that("mariadb_uint64 stays exact after operations that request writable data", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  values <- c("18446744073709551615", "9007199254740993", NA, "5")
  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_uint64_writable (id INT, x BIGINT UNSIGNED)")
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_uint64_writable VALUES",
      "(1, 18446744073709551615), (2, 9007199254740993), (3, NULL), (4, 5)"
    )
  )

  x <- dbGetQuery(con, "SELECT x FROM test_fetch_uint64_writable ORDER BY id")$x

  c(x)
  range(x, na.rm = TRUE)
  cumsum(x)
  ifelse(x > 1, x, 0)
  unlist(list(x))
  which.max(x)
  cbind(x)
  expect_identical(as.character(x), values)
  expect_output(print(x), "18446744073709551615", fixed = TRUE)
  expect_identical(bit64::as.integer64(x[2]), bit64::as.integer64(values[2]))

  # Modified elements use the doubles,
  # those that are not integers in [0, 2^64) give NA
  y <- x
  y[2] <- 7
  y[3] <- 3
  y[4] <- 1.5
  expect_identical(as.character(y), c(values[1], "7", "3", NA))
  expect_identical(as.character(x), values)
  y[1] <- 2^65
  expect_identical(as.character(y)[1], NA_character_)
  expect_warning(
    expect_identical(bit64::as.integer64(y), bit64::as.integer64(c(NA, 7, 3, 1))),
    "1 value(s) of 2^63 or above",
    fixed = TRUE
  )

  # Without stored values, the doubles are formatted exactly
  z <- structure(c(2^64, 2^63, 2^53 + 2, -1, NA), class = c("mariadb_uint64", "numeric"))
  expect_identical(
    as.character(z),
    c(NA, "9223372036854775808", "9007199254740994", NA, NA)
  )
})

test_that("mariadb_uint64 stays exact after setting attributes", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  # R wraps shared vectors of 64 or more elements when setting attributes
  n <- 100
  values <- paste0("1844674407370955", 1615 - seq_len(n))
  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_uint64_wrapper (id INT, x BIGINT UNSIGNED)")
  dbExecute(
    con,
    paste0(
      "INSERT INTO test_fetch_uint64_wrapper VALUES ",
      paste0("(", seq_len(n), ", ", values, ")", collapse = ", ")
    )
  )
  x <- dbGetQuery(con, "SELECT x FROM test_fetch_uint64_wrapper ORDER BY id")$x
  expect_identical(as.character(x), values)

  y <- x
  names(y) <- paste0("n", seq_len(n))
  expect_identical(as.character(y), setNames(values, names(y)))
  expect_identical(as.character(y[c("n1", "n2")]), setNames(values[1:2], c("n1", "n2")))
  expect_identical(as.character(y[-(3:n)]), setNames(values[1:2], c("n1", "n2")))
  expect_output(print(y), values[1], fixed = TRUE)

  z <- x
  attr(z, "foo") <- 1
  expect_identical(as.character(z), values)
  expect_identical(as.character(z[1:2]), values[1:2])

  w <- structure(x, foo = 1)
  expect_identical(as.character(w), values)
  expect_warning(
    expect_identical(bit64::as.integer64(w), bit64::as.integer64(rep(NA, n))),
    "100 value(s) of 2^63 or above",
    fixed = TRUE
  )

  # Modified elements use the doubles
  w[1] <- 3
  expect_identical(as.character(w), c("3", values[-1]))
  expect_identical(as.character(x), values)
})

test_that("arithmetic of mariadb_uint64 with integer64 gives integer64", {
  # R < 4.3.0 warns about incompatible methods and returns wrong results
  skip_if(getRversion() < "4.3.0")
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_uint64_integer64 (id INT, x BIGINT UNSIGNED)")
  dbExecute(
    con,
    "INSERT INTO test_fetch_uint64_integer64 VALUES (1, 9007199254740993), (2, NULL), (3, 5)"
  )

  x <- dbGetQuery(con, "SELECT x FROM test_fetch_uint64_integer64 ORDER BY id")$x
  one <- bit64::as.integer64(1)
  expected <- bit64::as.integer64(c("9007199254740994", NA, "6"))

  expect_identical(x + one, expected)
  # bit64's method keeps the class of the longer operand
  expect_s3_class(one + x, "integer64")
  expect_identical(as.character(one + x), as.character(expected))
  expect_output(print(one + x), "9007199254740994", fixed = TRUE)
  expect_identical(bit64::as.integer64(one + x), expected)
  expect_identical(bit64::as.integer64(c(1, 1, 1)) + x, expected)
  expect_identical(x == bit64::as.integer64("9007199254740993"), c(TRUE, NA, FALSE))

  # Unary operators on results of bit64's methods
  m <- one + x
  expect_identical(bit64::as.integer64(-m), -expected)
  expect_identical(bit64::as.integer64(abs(-m)), expected)
  expect_identical(!m, c(FALSE, NA, FALSE))

  # Other operands use the doubles
  expect_identical(x + 1L, c(9007199254740993 + 1, NA, 6))
  expect_identical(-x, c(-9007199254740993, NA, -5))
})

test_that("subsets of mariadb_uint64 do not keep the fetched data alive", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_uint64_release (id INT, x BIGINT UNSIGNED, s LONGTEXT)")
  dbExecute(
    con,
    "INSERT INTO test_fetch_uint64_release VALUES (1, 18446744073709551615, 'a'), (2, 9007199254740993, 'b')"
  )

  out <- dbGetQuery(con, "SELECT x, s FROM test_fetch_uint64_release ORDER BY id")
  s <- out$s
  expect_identical(altrep_chunk_use_count_(s), 2L)

  x <- out$x
  y <- x[1]
  z <- x
  z[2] <- 3
  expect_identical(altrep_chunk_use_count_(y), 0L)
  expect_identical(altrep_chunk_use_count_(z), 0L)

  rm(x, out)
  gc()
  expect_identical(altrep_chunk_use_count_(s), 1L)
  expect_identical(as.character(y), "18446744073709551615")
  expect_identical(as.character(z), c("18446744073709551615", "3"))
})

test_that("bigint = applies to BIGINT", {
  # mariadbDefault() skips if the test database is not available,
  # mariadb_default() is needed for the bigint argument
  dbDisconnect(mariadbDefault())

  values <- c(
    "2147483647", "2147483648", "-2147483647", "-2147483648",
    "9007199254740993", "9223372036854775807", "-9223372036854775807"
  )
  expected <- list(
    integer64 = bit64::as.integer64(c(values, NA)),
    integer = c(2147483647L, NA, -2147483647L, NA, NA, NA, NA, NA),
    numeric = c(as.numeric(values), NA),
    character = c(values, NA)
  )

  for (bigint in names(expected)) {
    con <- local_mariadb_bigint(bigint)
    dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_bigint (id INT, x BIGINT)")
    dbExecute(
      con,
      paste0(
        "INSERT INTO test_fetch_bigint VALUES ",
        paste0("(", seq_along(values), ", ", values, ")", collapse = ", "),
        ", (8, NULL)"
      )
    )
    x <- dbGetQuery(con, "SELECT x FROM test_fetch_bigint ORDER BY id")$x

    expect_identical(x, expected[[bigint]], label = bigint)
    expect_identical(
      altrep_class_(x),
      switch(bigint,
        integer64 = "",
        integer = "mariadb_altint",
        numeric = "mariadb_altreal",
        character = "mariadb_altstring"
      ),
      label = bigint
    )
  }
})

test_that("bigint = applies to BIGINT UNSIGNED", {
  dbDisconnect(mariadbDefault())

  values <- c("2147483647", "2147483648", "9007199254740993", "18446744073709551615")
  expected <- list(
    integer = c(2147483647L, NA, NA, NA, NA),
    numeric = c(as.numeric(values), NA),
    character = c(values, NA)
  )

  for (bigint in names(expected)) {
    con <- local_mariadb_bigint(bigint)
    dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_bigint_unsigned (id INT, x BIGINT UNSIGNED)")
    dbExecute(
      con,
      paste0(
        "INSERT INTO test_fetch_bigint_unsigned VALUES ",
        paste0("(", seq_along(values), ", ", values, ")", collapse = ", "),
        ", (5, NULL)"
      )
    )
    x <- dbGetQuery(con, "SELECT x FROM test_fetch_bigint_unsigned ORDER BY id")$x

    expect_identical(x, expected[[bigint]], label = bigint)
  }
})

test_that("dbColumnInfo() and empty fetches follow bigint =", {
  dbDisconnect(mariadbDefault())

  types <- list(
    integer64 = c("integer64", "mariadb_uint64"),
    integer = c("integer", "integer"),
    numeric = c("double", "double"),
    character = c("string", "string")
  )
  # Empty results have no S3 classes, as before
  empty <- list(
    integer64 = c("double", "double"),
    integer = c("integer", "integer"),
    numeric = c("double", "double"),
    character = c("character", "character")
  )

  for (bigint in names(types)) {
    con <- local_mariadb_bigint(bigint)
    dbExecute(con, "CREATE TEMPORARY TABLE test_fetch_column_info (b BIGINT, u BIGINT UNSIGNED, i INT UNSIGNED)")
    rs <- dbSendQuery(con, "SELECT b, u, i FROM test_fetch_column_info")
    info <- dbColumnInfo(rs)
    out <- dbFetch(rs, n = 0)
    dbClearResult(rs)

    expect_identical(info$type, c(types[[bigint]], "double"), label = bigint)
    expect_identical(
      unname(vapply(out, typeof, character(1))),
      c(empty[[bigint]], "double"),
      label = bigint
    )
  }
})

test_that("chunked fetch of unsigned and 64-bit columns", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE test_fetch_integer_chunks (id INT, i INT UNSIGNED, b BIGINT, u BIGINT UNSIGNED)"
  )
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_integer_chunks VALUES",
      "(1, 4294967295, 9223372036854775807, 18446744073709551615),",
      "(2, NULL, NULL, NULL),",
      "(3, 2147483648, -9223372036854775807, 9223372036854775808),",
      "(4, 0, 0, 0),",
      "(5, 1, -1, 9007199254740993)"
    )
  )

  rs <- dbSendQuery(con, "SELECT i, b, u FROM test_fetch_integer_chunks ORDER BY id")
  withr::defer(dbClearResult(rs))

  chunks <- list()
  while (!dbHasCompleted(rs)) {
    chunks[[length(chunks) + 1]] <- dbFetch(rs, n = 2)
  }

  expect_identical(vapply(chunks, nrow, integer(1)), c(2L, 2L, 1L))
  expect_identical(
    unlist(lapply(chunks, function(x) x$i)),
    c(4294967295, NA, 2147483648, 0, 1)
  )
  expect_identical(
    do.call(c, lapply(chunks, function(x) x$b)),
    bit64::as.integer64(c("9223372036854775807", NA, "-9223372036854775807", "0", "-1"))
  )
  expect_identical(
    unlist(lapply(chunks, function(x) as.character(x$u))),
    c("18446744073709551615", NA, "9223372036854775808", "0", "9007199254740993")
  )
})
