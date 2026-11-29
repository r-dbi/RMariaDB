test_that("dbBind() accepts parameters whose names are all empty (#599)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  # MariaDB keeps integer placeholders integer,
  # MySQL needs a CAST() for a stable column type
  if (is_mariadb_server(con)) {
    sql <- "SELECT ? AS a, ? AS b"
    expected <- data.frame(a = 1L, b = 2L)
  } else {
    sql <- "SELECT CAST(? AS CHAR) AS a, CAST(? AS CHAR) AS b"
    expected <- data.frame(a = "1", b = "2")
  }
  rs <- dbSendQuery(con, sql)
  on.exit(dbClearResult(rs), add = TRUE, after = FALSE)

  dbBind(rs, setNames(list(1L, 2L), c("", NA)))
  expect_equal(dbFetch(rs), expected, ignore_attr = TRUE)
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
