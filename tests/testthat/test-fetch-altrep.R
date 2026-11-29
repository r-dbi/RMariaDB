test_that("fetched atomic columns are lazy ALTREP vectors", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  # Declared column types: MySQL types the literal 1 as BIGINT, MariaDB as INT
  dbExecute(
    con,
    paste(
      "CREATE TEMPORARY TABLE test_fetch_altrep_lazy",
      "(i INT, d DOUBLE, s VARCHAR(10), bi BIGINT, dt DATE)"
    )
  )
  dbExecute(
    con,
    "INSERT INTO test_fetch_altrep_lazy VALUES (1, 1.5, 'a', 9999999999, '2024-01-02')"
  )

  out <- dbGetQuery(con, "SELECT * FROM test_fetch_altrep_lazy")

  expect_identical(
    vapply(out, altrep_class_, character(1)),
    c(
      i = "mariadb_altint",
      d = "mariadb_altreal",
      s = "mariadb_altstring",
      # integer64 is built eagerly, see test-fetch-integers.R
      bi = "",
      dt = "mariadb_altreal"
    )
  )
  expect_false(any(vapply(out, altrep_is_materialized_, logical(1))))

  # Element access reads from the chunk, arithmetic materializes
  expect_identical(out$i[[1]], 1L)
  expect_false(altrep_is_materialized_(out$i))
  expect_identical(out$i + 1L, 2L)
  expect_true(altrep_is_materialized_(out$i))
  expect_identical(out$i, 1L)
})

test_that("fetched values are the same as before, including NULL", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    paste(
      "CREATE TEMPORARY TABLE test_fetch_altrep_types (",
      "id INT, i INT, bi BIGINT, d DOUBLE, s VARCHAR(10), dt DATE, dtm DATETIME(6),",
      "tm TIME(6), b1 BIT(1), bl BLOB)"
    )
  )
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_altrep_types VALUES",
      "(1, 1, 1099511627777, 1.5, 'hé', '2024-02-29', '2024-02-29 23:59:59.5',",
      "'-01:02:03.25', b'1', 'ab'),",
      "(2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),",
      "(3, -5, -3, -0.25, '', '1970-01-01', '1970-01-01 00:00:00', '00:00:00', b'0', '')"
    )
  )

  out <- dbGetQuery(con, "SELECT * FROM test_fetch_altrep_types ORDER BY id")

  expect_identical(out$i, c(1L, NA, -5L))
  expect_identical(out$bi, bit64::as.integer64(c("1099511627777", NA, "-3")))
  expect_identical(out$d, c(1.5, NA, -0.25))
  expect_identical(out$s, c("hé", NA, ""))
  expect_identical(Encoding(out$s[[1]]), "UTF-8")
  expect_identical(out$dt, as.Date(c("2024-02-29", NA, "1970-01-01")))
  expect_identical(out$dtm, .POSIXct(c(1709251199.5, NA, 0), tz = "UTC"))
  expect_identical(out$tm, hms::hms(c(-3723.25, NA, 0)))
  expect_identical(out$b1, c(TRUE, NA, FALSE))
  expect_identical(out$bl, blob::as_blob(list(charToRaw("ab"), NULL, raw())))
})

test_that("bigint = is applied to ALTREP columns", {
  # mariadbDefault() skips if the test database is not available,
  # mariadb_default() is needed for the bigint argument
  dbDisconnect(mariadbDefault())
  con <- mariadb_default(bigint = "integer")
  withr::defer(dbDisconnect(con))

  sql <- "SELECT CAST(3000000000 AS SIGNED) - 2999999997 AS a UNION ALL SELECT NULL"
  expect_identical(dbGetQuery(con, sql)$a, c(3L, NA))
})

test_that("chunked fetch returns all rows, also n = Inf and n = 0", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  n <- 2500L
  data <- data.frame(
    a = seq_len(n),
    b = seq_len(n) / 4,
    c = sprintf("s%04d", seq_len(n))
  )
  dbWriteTable(con, "test_fetch_altrep_chunks", data, temporary = TRUE)
  sql <- "SELECT a, b, c FROM test_fetch_altrep_chunks ORDER BY a"

  expect_identical(dbGetQuery(con, sql), data)
  expect_identical(dbGetQuery(con, sql, n = Inf), data)

  rs <- dbSendQuery(con, sql)
  withr::defer(dbClearResult(rs))

  empty <- dbFetch(rs, n = 0)
  expect_identical(empty, data[0, ])

  chunks <- list()
  while (!dbHasCompleted(rs)) {
    chunks[[length(chunks) + 1]] <- dbFetch(rs, n = 1000)
  }

  expect_identical(vapply(chunks, nrow, integer(1)), c(1000L, 1000L, 500L))
  expect_identical(altrep_class_(chunks[[2]]$c), "mariadb_altstring")
  all <- do.call(rbind, chunks)
  rownames(all) <- NULL
  expect_identical(all, data)
  expect_identical(dbGetRowCount(rs), n)
  expect_identical(nrow(dbFetch(rs)), 0L)
})

test_that("subsetting ALTREP columns", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE test_fetch_altrep_subset (id INT, a INT, b DOUBLE, c VARCHAR(10))"
  )
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_altrep_subset VALUES",
      "(1, 1, 0.5, 'x'), (2, NULL, NULL, NULL), (3, 3, 2.5, 'z')"
    )
  )
  out <- dbGetQuery(con, "SELECT a, b, c FROM test_fetch_altrep_subset ORDER BY id")

  expect_identical(out$a[c(3, 1)], c(3L, 1L))
  expect_identical(out$b[-1], c(NA, 2.5))
  expect_identical(out$c[c(TRUE, FALSE, TRUE)], c("x", "z"))
  expect_identical(out$c[4], NA_character_)
  expect_identical(
    out[2:3, ],
    data.frame(a = c(NA, 3L), b = c(NA, 2.5), c = c(NA, "z"), row.names = 2:3)
  )
  expect_identical(rev(out$a), c(3L, NA, 1L))
  expect_identical(which(is.na(out$c)), 2L)
})

test_that("modifying a column changes neither other columns nor other references", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE test_fetch_altrep_modify (id INT, a INT, b DOUBLE, c VARCHAR(10))"
  )
  dbExecute(
    con,
    "INSERT INTO test_fetch_altrep_modify VALUES (1, 1, 0.5, 'x'), (2, 2, 1.5, 'y')"
  )
  out <- dbGetQuery(con, "SELECT a, b, c FROM test_fetch_altrep_modify ORDER BY id")
  a <- out$a
  c <- out$c

  out$a[1] <- 10L
  out$b[2] <- 0
  out$c[1] <- "changed"

  expect_identical(out$a, c(10L, 2L))
  expect_identical(out$b, c(0.5, 0))
  expect_identical(out$c, c("changed", "y"))
  expect_identical(a, c(1L, 2L))
  expect_identical(c, c("x", "y"))

  a[2] <- 20L
  c[2] <- "z"
  expect_identical(a, c(1L, 20L))
  expect_identical(c, c("x", "z"))
  expect_identical(out$a, c(10L, 2L))
  expect_identical(out$c, c("changed", "y"))
})

test_that("saveRDS() and readRDS() roundtrip to plain vectors", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    paste(
      "CREATE TEMPORARY TABLE test_fetch_altrep_rds",
      "(id INT, a INT, b DOUBLE, c VARCHAR(10), d BIGINT, e TIME)"
    )
  )
  dbExecute(
    con,
    paste(
      "INSERT INTO test_fetch_altrep_rds VALUES",
      "(1, 1, 0.5, 'x', 5, '01:00:00'), (2, NULL, NULL, NULL, NULL, NULL)"
    )
  )
  out <- dbGetQuery(con, "SELECT a, b, c, d, e FROM test_fetch_altrep_rds ORDER BY id")
  path <- withr::local_tempfile(fileext = ".rds")
  saveRDS(out, path)
  back <- readRDS(path)

  expect_identical(back, out)
  expect_identical(vapply(back, altrep_class_, character(1)), c(a = "", b = "", c = "", d = "", e = ""))
  expect_identical(unserialize(serialize(out, NULL)), out)
})

test_that("columns survive dbClearResult(), dbDisconnect() and gc()", {
  con <- mariadbDefault()

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE test_fetch_altrep_survive (id INT, a INT, b VARCHAR(10))"
  )
  dbExecute(
    con,
    "INSERT INTO test_fetch_altrep_survive VALUES (1, 1, 'x'), (2, 2, 'y'), (3, 3, 'z')"
  )

  rs <- dbSendQuery(con, "SELECT a, b FROM test_fetch_altrep_survive ORDER BY id")
  first <- dbFetch(rs, n = 1)
  second <- dbFetch(rs)
  dbClearResult(rs)
  dbDisconnect(con)

  a <- second$a
  rm(second)
  gc()
  gc()

  expect_identical(first, data.frame(a = 1L, b = "x"))
  expect_identical(a, 2:3)
  expect_identical(altrep_class_(a), "mariadb_altint")
})

test_that("a materialized column releases the chunk", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  dbExecute(
    con,
    "CREATE TEMPORARY TABLE test_fetch_altrep_release (id INT, a INT, b VARCHAR(10), c DOUBLE)"
  )
  dbExecute(
    con,
    "INSERT INTO test_fetch_altrep_release VALUES (1, 1, 'x', 0.5), (2, 2, 'y', NULL)"
  )
  out <- dbGetQuery(con, "SELECT a, b, c FROM test_fetch_altrep_release ORDER BY id")
  a <- out$a
  b <- out$b
  # Each ALTREP column holds one reference to the chunk,
  # and the result holds none after dbGetQuery().
  expect_identical(altrep_chunk_use_count_(a), ncol(out))

  # Materialize, then drop the data frame and the other columns
  altrep_materialize_(a)
  expect_true(altrep_is_materialized_(a))
  expect_identical(altrep_chunk_use_count_(a), 0L)
  expect_identical(altrep_chunk_use_count_(b), 2L)
  rm(out)
  gc()
  expect_identical(altrep_chunk_use_count_(b), 1L)

  # Reads through Elt() cache the elements and may keep the chunk
  expect_identical(paste0(b, "!"), c("x!", "y!"))
  expect_lte(altrep_chunk_use_count_(b), 1L)
  altrep_materialize_(b)
  expect_true(altrep_is_materialized_(b))
  expect_identical(altrep_chunk_use_count_(b), 0L)
  gc()
  gc()

  expect_identical(a, 1:2)
  expect_identical(a[2], 2L)
  expect_identical(b, c("x", "y"))
  expect_identical(b[[1]], "x")
  expect_identical(length(a), 2L)
  expect_identical(altrep_class_(a), "mariadb_altint")
})

test_that("string elements stay valid under gctorture()", {
  con <- mariadbDefault()
  withr::defer(dbDisconnect(con))

  out <- dbGetQuery(
    con,
    paste(
      "SELECT 'first' AS s UNION ALL SELECT NULL UNION ALL SELECT ''",
      "UNION ALL SELECT 'fourth' UNION ALL SELECT 'fifth' UNION ALL SELECT 'sixth'"
    )
  )
  s <- out$s

  gctorture(TRUE)
  first <- s[1:5]
  again <- s[c(1, 4, 1, 6)]
  elt <- s[[4]]
  gctorture(FALSE)

  expect_identical(first, c("first", NA, "", "fourth", "fifth"))
  expect_identical(again, c("first", "fourth", "first", "sixth"))
  expect_identical(elt, "fourth")
  expect_false(altrep_is_materialized_(s))
  expect_identical(s, c("first", NA, "", "fourth", "fifth", "sixth"))
})
