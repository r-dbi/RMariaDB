# The type of a result column that is just a placeholder
# is known only after the parameters are bound (#604).

test_that("placeholder columns keep the type of the parameter (#604)", {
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

  params <- list(blob::blob(NULL, as.raw(1:3)))
  out <- dbGetQuery(con, "SELECT ? AS x", params = params)
  expect_identical(out$x, blob::blob(NULL, as.raw(1:3)))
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
