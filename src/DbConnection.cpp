#include "pch.h"
#include "DbConnection.h"
#include "DbResult.h"
#include "DeferredWarnings.h"

DbConnection::DbConnection()
    : pConn_(NULL), pCurrentResult_(NULL), transacting_(false) {}

DbConnection::~DbConnection() {
  if (is_valid()) {
    // Queue only, a destructor must not call into R.
    // The next call into the library signals it,
    // the call that triggered garbage collection is unrelated.
    // A result keeps its connection alive,
    // so disconnect() finds no result here
    // and queues nothing for the current call.
    try {
      defer_pending_warning(
        "A connection from an earlier operation was garbage-collected "
        "without dbDisconnect(): "
        "call dbDisconnect() when finished working with a connection"
      );
    } catch (...) {
      // A destructor must not throw, not even std::bad_alloc.
    }
    disconnect();
  }
}

namespace {

// Translates the `ssl.mode` argument of dbConnect()
// into client library options.
// The R code has checked that the mode is one of the documented values.
// Constructed before mysql_init(), so that an unsupported mode leaks nothing.
struct SslMode {
  // Empty if `ssl.mode` is NULL: leave the client default alone.
  std::string mode;
#if RMARIADB_HAVE_SSL_ENFORCE
  my_bool enforce;
  my_bool verify;
#elif RMARIADB_MYSQL_8_OR_LATER
  unsigned int value;
#endif

  explicit SslMode(const cpp11::sexp& ssl_mode) {
    if (Rf_isNull(ssl_mode)) {
      return;
    }
    mode = cpp11::as_cpp<std::string>(ssl_mode);
#if RMARIADB_HAVE_SSL_ENFORCE
    // Connector/C has a single switch for verification,
    // which checks both the certificate chain and the host name.
    if (mode == "verify_ca") {
      cpp11::stop(
        "`ssl.mode = \"verify_ca\"` is not supported by "
        "MariaDB Connector/C %s, which cannot verify the certificate "
        "without the host name. "
        "Use `ssl.mode = \"verify_identity\"` instead.",
        MARIADB_PACKAGE_VERSION
      );
    }
    enforce = (mode != "disabled");
    verify = (mode == "verify_identity");
#elif RMARIADB_MYSQL_8_OR_LATER
    if (mode == "disabled") {
      value = SSL_MODE_DISABLED;
    } else if (mode == "preferred") {
      value = SSL_MODE_PREFERRED;
    } else if (mode == "required") {
      value = SSL_MODE_REQUIRED;
    } else if (mode == "verify_ca") {
      value = SSL_MODE_VERIFY_CA;
    } else {
      value = SSL_MODE_VERIFY_IDENTITY;
    }
#else
    cpp11::stop(
      "`ssl.mode` is not supported by the client library %s "
      "that RMariaDB was built with.",
      mysql_get_client_info()
    );
#endif
  }

  void apply(MYSQL* conn) const {
    if (mode.empty()) {
      return;
    }
#if RMARIADB_HAVE_SSL_ENFORCE
    mysql_options(conn, MYSQL_OPT_SSL_ENFORCE, &enforce);
    mysql_options(conn, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &verify);
#elif RMARIADB_MYSQL_8_OR_LATER
    mysql_options(conn, MYSQL_OPT_SSL_MODE, &value);
#endif
  }

  // Connector/C falls back to an unencrypted connection
  // if the server does not offer TLS and verification is off.
  bool must_be_encrypted() const {
    return !mode.empty() && mode != "disabled" && mode != "preferred";
  }
};

}  // namespace

void DbConnection::connect(
  const cpp11::sexp& host,
  const cpp11::sexp& user,
  const cpp11::sexp& password,
  const cpp11::sexp& db,
  unsigned int port,
  const cpp11::sexp& unix_socket,
  unsigned long client_flag,
  const cpp11::sexp& group,
  const cpp11::sexp& default_file,
  const cpp11::sexp& ssl_key,
  const cpp11::sexp& ssl_cert,
  const cpp11::sexp& ssl_ca,
  const cpp11::sexp& ssl_capath,
  const cpp11::sexp& ssl_cipher,
  const cpp11::sexp& ssl_mode,
  int timeout,
  bool reconnect
) {
  const SslMode ssl_mode_opt(ssl_mode);

  this->pConn_ = mysql_init(NULL);
  bool reconnect = 1;
  mysql_options(this->pConn_, MYSQL_OPT_RECONNECT, &reconnect);
  // Enable LOCAL INFILE for fast data ingest
  unsigned int local_infile = 1;
  mysql_options(this->pConn_, MYSQL_OPT_LOCAL_INFILE, &local_infile);
  // Default to UTF-8
  mysql_options(this->pConn_, MYSQL_SET_CHARSET_NAME, "utf8mb4");
  if (!Rf_isNull(group)) {
    mysql_options(
      this->pConn_,
      MYSQL_READ_DEFAULT_GROUP,
      cpp11::as_cpp<std::string>(group).c_str()
    );
  }
  if (!Rf_isNull(default_file)) {
    mysql_options(
      this->pConn_,
      MYSQL_READ_DEFAULT_FILE,
      cpp11::as_cpp<std::string>(default_file).c_str()
    );
  }

  // Set SSL options
  if (client_flag & CLIENT_SSL) {
#if RMARIADB_MYSQL_8_OR_LATER
    // MySQL 8.0 deprecated the enforce SSL flag in prefernce to defining an SSL
    // MODE
    unsigned int ssl_mode_ = SSL_MODE_REQUIRED;
    mysql_options(this->pConn_, MYSQL_OPT_SSL_MODE, &ssl_mode_);
#elif MYSQL_VERSION_ID >= 50700
    my_bool use_ssl_ = 1;
    mysql_options(this->pConn_, MYSQL_OPT_SSL_ENFORCE, &use_ssl_);
#else
    mysql_ssl_set(
      this->pConn_,
      Rf_isNull(ssl_key) ? NULL : cpp11::as_cpp<std::string>(ssl_key).c_str(),
      Rf_isNull(ssl_cert) ? NULL : cpp11::as_cpp<std::string>(ssl_cert).c_str(),
      Rf_isNull(ssl_ca) ? NULL : cpp11::as_cpp<std::string>(ssl_ca).c_str(),
      Rf_isNull(ssl_capath) ? NULL
                            : cpp11::as_cpp<std::string>(ssl_capath).c_str(),
      Rf_isNull(ssl_cipher) ? NULL
                            : cpp11::as_cpp<std::string>(ssl_cipher).c_str()
    );
#endif
    // From MySQL manual: Do not set this option within an application program;
    // it is set internally in the client library. Instead the application
    // program should set mysql_options
    client_flag &= ~CLIENT_SSL;
  }
  if (client_flag & CLIENT_SSL_VERIFY_SERVER_CERT) {
#if RMARIADB_MYSQL_8_OR_LATER
    // Note: in MySQL 8.0, there is only mode, so we "upgrade" the mode to
    // verify identity. Also, MySQL 8.0 has the ability to just verify the
    // server CA, but our interface doesn't define that. If that is the desired
    // SSL mode, then configure that via a defaults file or group definition.
    unsigned int ssl_mode_ = SSL_MODE_VERIFY_IDENTITY;
    mysql_options(this->pConn_, MYSQL_OPT_SSL_MODE, &ssl_mode_);
#else
    my_bool verify_server_cert_ = 1;
    mysql_options(
      this->pConn_,
      MYSQL_OPT_SSL_VERIFY_SERVER_CERT,
      (void*)&verify_server_cert_
    );
#endif
    client_flag &= ~CLIENT_SSL_VERIFY_SERVER_CERT;
  }
#if MYSQL_VERSION_ID >= 50700
  if (!Rf_isNull(ssl_key)) {
    mysql_options(
      this->pConn_,
      MYSQL_OPT_SSL_KEY,
      cpp11::as_cpp<std::string>(ssl_key).c_str()
    );
  }
  if (!Rf_isNull(ssl_cert)) {
    mysql_options(
      this->pConn_,
      MYSQL_OPT_SSL_CERT,
      cpp11::as_cpp<std::string>(ssl_cert).c_str()
    );
  }
  if (!Rf_isNull(ssl_ca)) {
    mysql_options(
      this->pConn_,
      MYSQL_OPT_SSL_CA,
      cpp11::as_cpp<std::string>(ssl_ca).c_str()
    );
  }
  if (!Rf_isNull(ssl_capath)) {
    mysql_options(
      this->pConn_,
      MYSQL_OPT_SSL_CAPATH,
      cpp11::as_cpp<std::string>(ssl_capath).c_str()
    );
  }
  if (!Rf_isNull(ssl_cipher)) {
    mysql_options(
      this->pConn_,
      MYSQL_OPT_SSL_CIPHER,
      cpp11::as_cpp<std::string>(ssl_cipher).c_str()
    );
  }
#endif
  ssl_mode_opt.apply(this->pConn_);
  if (timeout > 0) {
    mysql_options(this->pConn_, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
  }
  if (reconnect) {
    my_bool reconnect_ = 1;
    mysql_options(this->pConn_, MYSQL_OPT_RECONNECT, &reconnect_);
  }

  if (!mysql_real_connect(
        this->pConn_,
        Rf_isNull(host) ? NULL : cpp11::as_cpp<std::string>(host).c_str(),
        Rf_isNull(user) ? NULL : cpp11::as_cpp<std::string>(user).c_str(),
        Rf_isNull(password) ? NULL
                            : cpp11::as_cpp<std::string>(password).c_str(),
        Rf_isNull(db) ? NULL : cpp11::as_cpp<std::string>(db).c_str(),
        port,
        Rf_isNull(unix_socket)
          ? NULL
          : cpp11::as_cpp<std::string>(unix_socket).c_str(),
        client_flag
      )) {
    std::string error = mysql_error(this->pConn_);
    std::string hint(
      mysql_errno(this->pConn_) == 2026 &&
          error.find("certificate") != std::string::npos
        ? "\nIf the server certificate is self-signed, "
          "pass its CA certificate as `ssl.ca`, "
          "or use `ssl.mode = \"required\"` to encrypt without verifying it."
        : ""
    );
    mysql_close(this->pConn_);
    this->pConn_ = NULL;
    cpp11::stop("Failed to connect: %s%s", error.c_str(), hint.c_str());
  }

#if RMARIADB_HAVE_SSL_ENFORCE
  if (ssl_mode_opt.must_be_encrypted() &&
      mysql_get_ssl_cipher(this->pConn_) == NULL) {
    mysql_close(this->pConn_);
    this->pConn_ = NULL;
    cpp11::stop(
      "Failed to connect: `ssl.mode = \"%s\"` requires TLS, "
      "but the connection is not encrypted. "
      "Authentication has already happened unencrypted; "
      "`ssl.mode = \"verify_identity\"` with `ssl.ca` fails before "
      "authentication.",
      ssl_mode_opt.mode.c_str()
    );
  }
#endif
}

void DbConnection::disconnect() {
  if (!is_valid()) {
    return;
  }

  if (has_query()) {
    defer_warning(
      "There is a result object still in use.\n"
      "It has been closed with the connection."
    );
  }

  try {
    mysql_close(get_conn());
  } catch (...) {};

  pConn_ = NULL;

  // Close the result only after the connection: mysql_close() detaches its
  // statements, so that mysql_stmt_close() only frees memory instead of
  // reading the remaining rows of an unbuffered result.
  // The result becomes invalid and its methods fail cleanly (#615).
  if (pCurrentResult_ != NULL) {
    reset_current_result(pCurrentResult_);
  }
}

bool DbConnection::is_valid() {
  return !!get_conn();
}

void DbConnection::check_connection() {
  if (!is_valid()) {
    cpp11::stop("Invalid or closed connection");
  }
}

cpp11::list DbConnection::info() {
  using namespace cpp11::literals;
  const char* ssl_cipher = mysql_get_ssl_cipher(pConn_);
  return cpp11::list(
    { "host"_nm = std::string(pConn_->host),
      "port"_nm = (pConn_->port != 0) ? pConn_->port : NA_INTEGER,
      "username"_nm = std::string(pConn_->user),
      "dbname"_nm = std::string(pConn_->db ? pConn_->db : ""),
      "con.type"_nm = std::string(mysql_get_host_info(pConn_)),
      "ssl.cipher"_nm = (ssl_cipher != NULL)
                          ? cpp11::as_sexp(std::string(ssl_cipher))
                          : R_NilValue,
      "client.version"_nm = std::string(mysql_get_client_info()),
      "client.version.int"_nm = (int)mysql_get_client_version(),
      "db.version"_nm = std::string(mysql_get_server_info(pConn_)),
      "db.version.int"_nm = (int)mysql_get_server_version(pConn_),
      "protocol.version"_nm = (int)mysql_get_proto_info(pConn_),
      "thread.id"_nm = (int)mysql_thread_id(pConn_),
      "client.flag"_nm = pConn_->client_flag,
      "server.capabilities"_nm = pConn_->server_capabilities,
      "status"_nm = (int)pConn_->status }
  );
}

MYSQL* DbConnection::get_conn() {
  return pConn_;
}

SEXP DbConnection::quote_string(const cpp11::r_string& input) {
  if (input == NA_STRING) {
    return get_null_string();
  }

  const auto input_str = static_cast<std::string>(input);
  const auto input_len = input_str.size();

  // Create buffer with enough room to escape every character
  std::string output = "'";
  output.resize(input_len * 2 + 3);

  size_t end =
    mysql_real_escape_string(pConn_, &output[1], input_str.c_str(), input_len);

  output.resize(end + 1);
  output.append("'");
  return Rf_mkCharCE(output.c_str(), CE_UTF8);
}

SEXP DbConnection::get_null_string() {
  static auto null = Rf_mkCharCE("NULL", CE_UTF8);
  return null;
}

void DbConnection::set_current_result(DbResult* pResult) {
  if (pResult == pCurrentResult_) {
    return;
  }

  // result_create() warns about cancelling the previous query
  // before any C++ work starts.
  if (pCurrentResult_ != NULL) {
    pCurrentResult_->close();
  }
  pCurrentResult_ = pResult;
}

void DbConnection::reset_current_result(DbResult* pResult) {
  // FIXME: What to do if not current result is reset?
  if (pResult != pCurrentResult_) {
    return;
  }

  pCurrentResult_->close();
  pCurrentResult_ = NULL;
}

bool DbConnection::is_current_result(const DbResult* pResult) const {
  return pCurrentResult_ == pResult;
}

bool DbConnection::has_query() {
  return pCurrentResult_ != NULL;
}

bool DbConnection::exec(const std::string& sql) {
  check_connection();

  if (mysql_real_query(pConn_, sql.data(), sql.size()) != 0) {
    cpp11::stop("Error executing query: %s", mysql_error(pConn_));
  }

  do {
    MYSQL_RES* res = mysql_store_result(pConn_);
    if (res != NULL) {
      mysql_free_result(res);
    }
  } while (mysql_next_result(pConn_) == 0);

  autocommit();

  return true;
}

void DbConnection::begin_transaction() {
  if (is_transacting()) {
    cpp11::stop("Nested transactions not supported.");
  }
  check_connection();

  transacting_ = true;
}

void DbConnection::commit() {
  if (!is_transacting()) {
    cpp11::stop("Call dbBegin() to start a transaction.");
  }
  check_connection();

  mysql_commit(get_conn());
  transacting_ = false;
}

void DbConnection::rollback() {
  if (!is_transacting()) {
    cpp11::stop("Call dbBegin() to start a transaction.");
  }
  check_connection();

  mysql_rollback(get_conn());
  transacting_ = false;
}

bool DbConnection::is_transacting() const {
  return transacting_;
}

void DbConnection::autocommit() {
  if (!is_transacting() && get_conn()) {
    mysql_commit(get_conn());
  }
}
