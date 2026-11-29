test_that("strings and blobs of any length are fetched in full", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  lengths <- c(0L, 1L, 255L, 256L, 257L, 5000L)
  for (n in lengths) {
    sql <- paste0("SELECT REPEAT('a', ", n, ") AS s, UNHEX(REPEAT('01', ", n, ")) AS b")
    out <- dbGetQuery(con, sql)
    expect_identical(out$s, strrep("a", n))
    expect_identical(out$b, blob::blob(rep(as.raw(1), n)))
  }
})

test_that("a long value after short ones in the same column", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  values <- c("a", strrep("b", 1000), "", NA, strrep("c", 300))
  out <- dbGetQuery(con, "SELECT ? AS x", params = list(values))
  expect_identical(out$x, values)
})
