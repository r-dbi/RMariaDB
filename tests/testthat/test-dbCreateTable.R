test_that("dbCreateTable() sizes character columns without values for any string (#585)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  long <- strrep("Adelie", 100)
  x <- data.frame(
    chr = character(),
    fct = factor(character()),
    stringsAsFactors = FALSE
  )
  dbCreateTable(con, "t585_empty", x, temporary = TRUE)
  y <- data.frame(chr = c("Adelie", long), fct = c("Adelie", long))
  expect_equal(dbAppendTable(con, "t585_empty", y), 2)
  expect_equal(dbReadTable(con, "t585_empty"), y)
})

test_that("dbCreateTable() sizes all-NA character columns for any string (#585)", {
  con <- mariadbDefault()
  on.exit(dbDisconnect(con))

  long <- strrep("Adelie", 100)
  x <- data.frame(chr = NA_character_, fct = factor(NA_character_))
  dbCreateTable(con, "t585_na", x, temporary = TRUE)
  y <- data.frame(chr = c("Adelie", long), fct = c("Adelie", long))
  expect_equal(dbAppendTable(con, "t585_na", y), 2)
  expect_equal(dbReadTable(con, "t585_na"), y)
})

test_that("dbDataType() sizes character columns from their values only if there are any (#585)", {
  expect_equal(dbDataType(MariaDB(), c("a", NA, "abc")), "VARCHAR(3)")
  expect_equal(dbDataType(MariaDB(), factor(c("ab", NA))), "VARCHAR(2)")
  expect_equal(dbDataType(MariaDB(), strrep("a", 256)), "TEXT")
  expect_equal(dbDataType(MariaDB(), character()), "TEXT")
  expect_equal(dbDataType(MariaDB(), NA_character_), "TEXT")
})
