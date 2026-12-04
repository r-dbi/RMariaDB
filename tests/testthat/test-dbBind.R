test_that("dbBind() accepts parameters whose names are all empty (#599)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  rs <- dbSendQuery(con, "SELECT CAST(? AS CHAR) AS a, CAST(? AS CHAR) AS b")
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  dbBind(rs, setNames(list(1L, 2L), c("", NA)))
  expect_equal(dbFetch(rs), data.frame(a = "1", b = "2"), ignore_attr = TRUE)
})

test_that("dbBind() accepts integer parameters whose names are all empty (#599)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  rs <- dbSendQuery(con, "SELECT ? AS a, ? AS b")
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  dbBind(rs, setNames(list(1L, 2L), c("", NA)))
  out <- dbFetch(rs)
  # A MySQL server returns BIGINT for an integer parameter, see ?dbBind
  expect_identical(as.integer(out$a), 1L)
  expect_identical(as.integer(out$b), 2L)
})

test_that("dbBind() rejects named parameters for anonymous placeholders", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  rs <- dbSendQuery(con, "SELECT ? AS a, ? AS b")
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  expect_error(
    dbBind(rs, list(1L, b = 2L)),
    "Cannot use named parameters for anonymous placeholders"
  )
})
