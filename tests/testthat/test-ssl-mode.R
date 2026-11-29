test_that("ssl.mode must be a known mode", {
  expect_error(
    dbConnect(MariaDB(), ssl.mode = "REQUIRED"),
    "must be one of"
  )
  expect_error(
    dbConnect(MariaDB(), ssl.mode = TRUE),
    "ssl.mode"
  )
})

test_that("ssl.mode cannot be combined with the CLIENT_SSL flags", {
  expect_error(
    dbConnect(MariaDB(), ssl.mode = "required", client.flag = CLIENT_SSL),
    "not both"
  )
  expect_error(
    dbConnect(
      MariaDB(),
      ssl.mode = "verify_identity",
      client.flag = bitwOr(CLIENT_COMPRESS, CLIENT_SSL_VERIFY_SERVER_CERT)
    ),
    "not both"
  )
})

test_that("ssl.mode = 'disabled' cannot be combined with ssl.* arguments", {
  expect_error(
    dbConnect(MariaDB(), ssl.mode = "disabled", ssl.ca = "ca.pem"),
    "cannot be combined"
  )
  expect_error(
    dbConnect(MariaDB(), ssl.mode = "disabled", ssl.cipher = ""),
    "cannot be combined"
  )
})

test_that("ssl.mode = 'required' encrypts without verification (#341, #631)", {
  con <- tls_connect(ssl.mode = "required")
  on.exit(dbDisconnect(con))

  expect_true(nzchar(tls_cipher(con)))
})

test_that("ssl.mode = 'preferred' encrypts if the server supports TLS", {
  con <- tls_connect(ssl.mode = "preferred")
  on.exit(dbDisconnect(con))

  expect_true(nzchar(tls_cipher(con)))
})

test_that("ssl.mode = 'disabled' is rejected by require_secure_transport (#341)", {
  expect_error(tls_connect(ssl.mode = "disabled"), "Failed to connect")
})

test_that("ssl.mode = 'verify_identity' fails without the CA (#631)", {
  # Skips unless the server certificate is signed by a private CA
  tls_test_ca()
  version <- dbGetInfo(MariaDB())$client.version
  local <- tls_test_args()$host %in% c("127.0.0.1", "::1")
  if (local && is_mariadb_connector_c() && version >= package_version("3.4")) {
    skip("MariaDB Connector/C >= 3.4 accepts an untrusted certificate on 127.0.0.1")
  }

  expect_error(
    tls_connect(ssl.mode = "verify_identity"),
    "certificate|CA"
  )
})

test_that("ssl.mode = 'verify_identity' succeeds with the CA", {
  ca <- tls_test_ca()
  con <- tls_connect(ssl.mode = "verify_identity", ssl.ca = ca)
  on.exit(dbDisconnect(con))

  expect_true(nzchar(tls_cipher(con)))
})

test_that("ssl.mode = 'verify_ca' needs the CA, or fails on Connector/C", {
  ca <- tls_test_ca()
  if (is_mariadb_connector_c()) {
    expect_error(
      tls_connect(ssl.mode = "verify_ca", ssl.ca = ca),
      "not supported"
    )
    return()
  }

  expect_error(tls_connect(ssl.mode = "verify_ca"), "certificate|CA")
  con <- tls_connect(ssl.mode = "verify_ca", ssl.ca = ca)
  on.exit(dbDisconnect(con))

  expect_true(nzchar(tls_cipher(con)))
})
