#include "pch.h"

#include <algorithm>

#include "MariaDataFrameSink.h"
#include "MariaUtils.h"
#include "integer64.h"

// Value conversions -----------------------------------------------------------

static double value_date_time(const MYSQL_TIME& mytime) {
  // Zero and partial zero dates are not valid dates
  if (mytime.year == 0 || mytime.month == 0 || mytime.day == 0) {
    return NA_REAL;
  }

  const int days = days_from_civil(mytime.year, mytime.month, mytime.day);
  double date_time = static_cast<double>(days) * 86400.0 +
                     static_cast<double>(mytime.hour) * (60.0 * 60) +
                     static_cast<double>(mytime.minute) * 60.0 +
                     static_cast<double>(mytime.second) +
                     static_cast<double>(mytime.second_part) / 1000000.0;
  return date_time;
}

static double value_date(const MYSQL_TIME& mytime) {
  // Zero and partial zero dates are not valid dates
  if (mytime.year == 0 || mytime.month == 0 || mytime.day == 0) {
    return NA_REAL;
  }

  const int days = days_from_civil(mytime.year, mytime.month, mytime.day);
  double date_time = static_cast<double>(days);
  return date_time;
}

static double value_time(const MYSQL_TIME& mytime) {
  return (static_cast<bool>(mytime.neg) ? -1.0 : 1.0) *
         (static_cast<double>(mytime.hour) * 3600.0 +
          static_cast<double>(mytime.minute) * 60.0 +
          static_cast<double>(mytime.second) +
          static_cast<double>(mytime.second_part) / 1000000.0);
}

static SEXP value_string(MariaRowView& row, int j) {
  const unsigned char* data = row.value_bytes(j);
  int len = static_cast<int>(row.value_length(j));
  if (len == 0) {
    return R_BlankString;
  }

  const char* val = reinterpret_cast<const char*>(data);
  return Rf_mkCharLenCE(val, len, CE_UTF8);
}

static SEXP value_raw(MariaRowView& row, int j) {
  const unsigned char* data = row.value_bytes(j);
  unsigned long len = row.value_length(j);
  SEXP bytes = Rf_allocVector(RAWSXP, len);
  if (len > 0) {
    memcpy(RAW(bytes), data, len);
  }

  return bytes;
}

// MariaDataFrameSink ----------------------------------------------------------

MariaDataFrameSink::MariaDataFrameSink(int n_max)
    : n_max_(n_max), n_(0), i_(0) {}

void MariaDataFrameSink::begin(
  const std::vector<std::string>& names,
  const std::vector<MariaFieldType>& types,
  const std::vector<MariaFieldInfo>& /*fields*/
) {
  types_ = types;
  n_ = (n_max_ < 0) ? 100 : n_max_;
  i_ = 0;
  out_ = df_create(types_, names, n_);
}

void MariaDataFrameSink::append(MariaRowView& row) {
  if (i_ >= n_) {
    n_ *= 2;
    out_ = df_resize(out_, n_);
  }

  const int p = static_cast<int>(types_.size());
  for (int j = 0; j < p; ++j) {
    set_value(out_[j], row, j);
  }

  ++i_;
}

int MariaDataFrameSink::remaining() const {
  if (n_max_ < 0) {
    return -1;
  }
  return std::max(n_max_ - i_, 0);
}

cpp11::list MariaDataFrameSink::get_data() {
  // As before the row sinks, a fetch of zero rows sets up no S3 classes
  if (n_max_ == 0) {
    return out_;
  }

  // Trim back to what we actually used
  if (i_ < n_) {
    out_ = df_resize(out_, i_);
  }
  // Set up S3 classes
  df_s3(out_, types_);

  return out_;
}

void MariaDataFrameSink::set_value(SEXP x, MariaRowView& row, int j) {
  const bool null = row.is_null(j);

  switch (types_[j]) {
  case MY_INT32:
    INTEGER(x)[i_] = null ? NA_INTEGER : row.value_int(j);
    break;
  case MY_INT64:
    INTEGER64(x)[i_] = null ? NA_INTEGER64 : row.value_int64(j);
    break;
  case MY_DBL:
    REAL(x)[i_] = null ? NA_REAL : row.value_double(j);
    break;
  case MY_DATE:
    REAL(x)[i_] = null ? NA_REAL : value_date(row.value_mysql_time(j));
    break;
  case MY_DATE_TIME:
    REAL(x)[i_] = null ? NA_REAL : value_date_time(row.value_mysql_time(j));
    break;
  case MY_TIME:
    REAL(x)[i_] = null ? NA_REAL : value_time(row.value_mysql_time(j));
    break;
  case MY_STR:
    SET_STRING_ELT(x, i_, null ? NA_STRING : value_string(row, j));
    break;
  case MY_RAW:
    SET_VECTOR_ELT(x, i_, null ? R_NilValue : value_raw(row, j));
    break;
  case MY_LGL:
    LOGICAL(x)[i_] = null ? NA_LOGICAL : static_cast<int>(row.value_bool(j));
    break;
  }
}
