#include "pch.h"

#include "MariaRow.h"
#include "MariaTypes.h"
#include "MariaUtils.h"
#include "integer64.h"

MariaRow::MariaRow() : pStatement_(NULL), n_(0) {}

MariaRow::~MariaRow() {}

void MariaRow::setup(
  MYSQL_STMT* pStatement,
  const std::vector<MariaFieldType>& types
) {
  pStatement_ = pStatement;
  types_ = types;
  n_ = static_cast<int>(types_.size());

  bindings_.resize(n_);
  buffers_.resize(n_);
  lengths_.resize(n_);
  nulls_.resize(n_);
  errors_.resize(n_);

  for (int j = 0; j < n_; ++j) {
    // http://dev.mysql.com/doc/refman/5.0/en/c-api-prepared-statement-type-codes.html
    switch (types_[j]) {
    case MY_INT32:
      bindings_[j].buffer_type = MYSQL_TYPE_LONG;
      buffers_[j].resize(4);
      break;
    case MY_INT64:
      bindings_[j].buffer_type = MYSQL_TYPE_LONGLONG;
      buffers_[j].resize(8);
      break;
    case MY_DBL:
      bindings_[j].buffer_type = MYSQL_TYPE_DOUBLE;
      buffers_[j].resize(8);
      break;
    case MY_DATE:
      bindings_[j].buffer_type = MYSQL_TYPE_DATE;
      buffers_[j].resize(sizeof(MYSQL_TIME));
      break;
    case MY_DATE_TIME:
      bindings_[j].buffer_type = MYSQL_TYPE_DATETIME;
      buffers_[j].resize(sizeof(MYSQL_TIME));
      break;
    case MY_TIME:
      bindings_[j].buffer_type = MYSQL_TYPE_TIME;
      buffers_[j].resize(sizeof(MYSQL_TIME));
      break;
    case MY_STR:
      bindings_[j].buffer_type = MYSQL_TYPE_STRING;
      // Values might be arbitrary length: see fetch_buffer() for details
      buffers_[j].resize(kVarBufferSize);
      break;
    case MY_RAW:
      bindings_[j].buffer_type = MYSQL_TYPE_BLOB;
      // Values might be arbitrary length: see fetch_buffer() for details
      buffers_[j].resize(kVarBufferSize);
      break;
    case MY_LGL:
      // BIT(1) is bound to logical, in absence of dedicated type
      bindings_[j].buffer_type = MYSQL_TYPE_BLOB;
      buffers_[j].resize(4);
      break;
    }

    lengths_[j] = buffers_[j].size();
    bindings_[j].buffer_length = buffers_[j].size();
    if (bindings_[j].buffer_length > 0) {
      bindings_[j].buffer = &buffers_[j][0];
    } else {
      bindings_[j].buffer = NULL;
    }
    bindings_[j].length = &lengths_[j];
    bindings_[j].is_null = &nulls_[j];
    bindings_[j].is_unsigned = true;
    bindings_[j].error = &errors_[j];
  }

  if (mysql_stmt_bind_result(pStatement, &bindings_[0]) != 0) {
    cpp11::stop("Error binding result: %s", mysql_stmt_error(pStatement));
  }
}

bool MariaRow::is_null(int j) {
  return nulls_[j] == 1;
}

int MariaRow::value_bool(int j) {
  if (is_null(j)) {
    return NA_LOGICAL;
  } else {
    return static_cast<int>(value_int(j) == 1);
  }
}

int MariaRow::value_int(int j) {
  return is_null(j) ? NA_INTEGER : *((int*)&buffers_[j][0]);
}

int64_t MariaRow::value_int64(int j) {
  return is_null(j) ? NA_INTEGER64 : *((int64_t*)&buffers_[j][0]);
}

double MariaRow::value_double(int j) {
  return is_null(j) ? NA_REAL : *((double*)&buffers_[j][0]);
}

SEXP MariaRow::value_string(int j) {
  if (is_null(j)) {
    return NA_STRING;
  }

  const unsigned char* data = fetch_buffer(j);
  int len = static_cast<int>(lengths_[j]);
  if (len == 0) {
    return R_BlankString;
  }

  const char* val = reinterpret_cast<const char*>(data);
  return Rf_mkCharLenCE(val, len, CE_UTF8);
}

SEXP MariaRow::value_raw(int j) {
  if (is_null(j)) {
    return R_NilValue;
  }

  const unsigned char* data = fetch_buffer(j);
  SEXP bytes = Rf_allocVector(RAWSXP, lengths_[j]);
  if (lengths_[j] > 0) {
    memcpy(RAW(bytes), data, lengths_[j]);
  }

  return bytes;
}

double MariaRow::value_date_time(int j) {
  if (is_null(j)) {
    return NA_REAL;
  }

  MYSQL_TIME* mytime = (MYSQL_TIME*)&buffers_[j][0];

  // Zero and partial zero dates are not valid dates
  if (mytime->year == 0 || mytime->month == 0 || mytime->day == 0) {
    return NA_REAL;
  }

  const int days = days_from_civil(mytime->year, mytime->month, mytime->day);
  double date_time = static_cast<double>(days) * 86400.0 +
                     static_cast<double>(mytime->hour) * (60.0 * 60) +
                     static_cast<double>(mytime->minute) * 60.0 +
                     static_cast<double>(mytime->second) +
                     static_cast<double>(mytime->second_part) / 1000000.0;
  return date_time;
}

double MariaRow::value_date(int j) {
  if (is_null(j)) {
    return NA_REAL;
  }

  MYSQL_TIME* mytime = (MYSQL_TIME*)&buffers_[j][0];

  // Zero and partial zero dates are not valid dates
  if (mytime->year == 0 || mytime->month == 0 || mytime->day == 0) {
    return NA_REAL;
  }

  const int days = days_from_civil(mytime->year, mytime->month, mytime->day);
  double date_time = static_cast<double>(days);
  return date_time;
}

double MariaRow::value_time(int j) {
  if (is_null(j)) {
    return NA_REAL;
  }

  MYSQL_TIME* mytime = (MYSQL_TIME*)&buffers_[j][0];
  return (static_cast<bool>(mytime->neg) ? -1.0 : 1.0) *
         (static_cast<double>(mytime->hour) * 3600.0 +
          static_cast<double>(mytime->minute) * 60.0 +
          static_cast<double>(mytime->second) +
          static_cast<double>(mytime->second_part) / 1000000.0);
}

void MariaRow::set_list_value(SEXP x, int i, int j) {
  switch (types_[j]) {
  case MY_INT32:
    INTEGER(x)[i] = value_int(j);
    break;
  case MY_INT64:
    INTEGER64(x)[i] = value_int64(j);
    break;
  case MY_DBL:
    REAL(x)[i] = value_double(j);
    break;
  case MY_DATE:
    REAL(x)[i] = value_date(j);
    break;
  case MY_DATE_TIME:
    REAL(x)[i] = value_date_time(j);
    break;
  case MY_TIME:
    REAL(x)[i] = value_time(j);
    break;
  case MY_STR:
    SET_STRING_ELT(x, i, value_string(j));
    break;
  case MY_RAW:
    SET_VECTOR_ELT(x, i, value_raw(j));
    break;
  case MY_LGL:
    LOGICAL(x)[i] = value_bool(j);
    break;
  }
}

// A string or blob column is bound to a buffer of kVarBufferSize bytes.
// mysql_stmt_fetch() copies as much of the value as fits
// and reports its full length.
// A longer value is fetched again in full into a separate buffer,
// the bound one must not move.
// The bound buffer must not be empty:
// the client libraries convert a floating-point value to a string
// with no more characters than the buffer holds,
// and report the length of that shortened string.
// With an empty buffer, MySQL's libmysqlclient
// reads a DOUBLE value of a column typed as a string as "".
const unsigned char* MariaRow::fetch_buffer(int j) {
  unsigned long length = lengths_[j];
  if (length <= buffers_[j].size()) {
    return buffers_[j].data();
  }

  long_buffer_.resize(length);

  MYSQL_BIND binding = bindings_[j];
  binding.buffer = long_buffer_.data();
  binding.buffer_length = length;

  int result = mysql_stmt_fetch_column(pStatement_, &binding, j, 0);
  if (result != 0) {
    cpp11::stop("Error fetching buffer: %s", mysql_stmt_error(pStatement_));
  }
  if (lengths_[j] != length) {
    cpp11::stop("Error fetching buffer: the length of the value has changed");
  }

  return long_buffer_.data();
}
