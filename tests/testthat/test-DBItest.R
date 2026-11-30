if (test_server_required() || (identical(Sys.getenv("NOT_CRAN"), "true") && test_server_available())) {

  skip_if_not_installed("DBItest")
  DBItest::test_all()

}
