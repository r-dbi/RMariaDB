#include "pch.h"
#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include "MariaBinding.h"
#include "integer64.h"

MariaBinding::MariaBinding() : statement(NULL), p(0), i(0), n_rows(0) {}

MariaBinding::~MariaBinding() {}

void MariaBinding::setup(MYSQL_STMT* statement_) {
  statement = statement_;
  p = static_cast<int>(mysql_stmt_param_count(statement));

  bindings.resize(p);
  types.resize(p);
  is_null.resize(p);
  time_buffers.resize(p);
  // Keeps the types of earlier bindings
  last_types.resize(p, -1);
}

void MariaBinding::init_binding(const cpp11::list& params_) {
  params = params_;

  if (params.size() == 0) {
    cpp11::stop("Query has no parameters");
  }

  if (p != params.size()) {
    cpp11::stop("Number of params don't match (%i vs %i)", p, params.size());
  }

  i = 0;

  for (int j = 0; j < p; ++j) {
    cpp11::sexp param(params[j]);
    const auto type = variable_type_from_object(param);
    types[j] = type;

    if (j == 0) {
      n_rows = Rf_xlength(param);
    }

    switch (type) {
    case MY_LGL:
      binding_update(j, MYSQL_TYPE_TINY, 1);
      break;
    case MY_INT32:
      binding_update(j, MYSQL_TYPE_LONG, 4);
      break;
    case MY_DBL:
      binding_update(j, MYSQL_TYPE_DOUBLE, 8);
      break;
    case MY_DATE:
      binding_update(j, MYSQL_TYPE_DATE, sizeof(MYSQL_TIME));
      break;
    case MY_DATE_TIME:
      binding_update(j, MYSQL_TYPE_DATETIME, sizeof(MYSQL_TIME));
      break;
    case MY_TIME:
      binding_update(j, MYSQL_TYPE_TIME, sizeof(MYSQL_TIME));
      break;
    case MY_STR:
      binding_update(j, MYSQL_TYPE_STRING, 0);
      break;
    case MY_RAW:
      binding_update(j, MYSQL_TYPE_BLOB, 0);
      break;
    case MY_INT64:
      binding_update(j, MYSQL_TYPE_LONGLONG, 0);
      break;
    }
  }
}

bool MariaBinding::bind_next_row() {
  if (i >= n_rows) {
    return false;
  }

  for (int j = 0; j < p; ++j) {
    bool missing = false;
    cpp11::sexp col(params[j]);

    switch (types[j]) {
    case MY_LGL:
      if (LOGICAL(col)[i] == NA_LOGICAL) {
        missing = true;
        break;
      }
      bindings[j].buffer = &LOGICAL(col)[i];
      break;
    case MY_INT32:
      if (INTEGER(col)[i] == NA_INTEGER) {
        missing = true;
        break;
      }
      bindings[j].buffer = &INTEGER(col)[i];
      break;
    case MY_DBL:
      if (ISNA(REAL(col)[i])) {
        missing = true;
        break;
      }
      bindings[j].buffer = &REAL(col)[i];
      break;
    case MY_STR:
      if (STRING_ELT(col, i) == NA_STRING) {
        missing = true;
        break;
      } else {
        SEXP string = STRING_ELT(col, i);
        bindings[j].buffer = const_cast<char*>(CHAR(string));
        bindings[j].buffer_length = Rf_length(string);
      }
      break;
    case MY_RAW:
      {
        SEXP raw = VECTOR_ELT(col, i);
        if (Rf_isNull(raw)) {
          missing = true;
        } else {
          bindings[j].buffer_length = Rf_length(raw);
          bindings[j].buffer = RAW(raw);
        }
        break;
      }
    case MY_DATE:
    case MY_DATE_TIME:
      if (ISNAN(REAL(col)[i])) {
        missing = true;
      } else {
        double val = REAL(col)[i];
        if (types[j] == MY_DATE) {
          set_date_buffer(j, static_cast<int>(::floor(val)));
          clear_time_buffer(j);
        } else {
          // Round to the nearest microsecond before splitting off the date,
          // so that a carry can roll over into the next day.
          const long long us_per_day = 86400LL * 1000000LL;
          long long micros = ::llround(val * 1000000.0);
          long long days = micros / us_per_day;
          if (micros % us_per_day < 0) {
            days--;
          }
          set_date_buffer(j, static_cast<int>(days));
          set_time_buffer(j, micros - days * us_per_day);
        }
        bindings[j].buffer_length = sizeof(MYSQL_TIME);
        bindings[j].buffer = &time_buffers[j];
      }
      break;
    case MY_TIME:
      if (ISNAN(REAL(col)[i])) {
        missing = true;
        break;
      } else {
        double val = REAL(col)[i];
        // The binary protocol sends the hours of a TIME value as one byte,
        // so whole days go into the day field (#609).
        const long long us_per_day = 86400LL * 1000000LL;
        const long long micros = ::llround(val * 1000000.0);
        clear_date_buffer(j);
        set_time_buffer(j, micros % us_per_day);
        time_buffers[j].neg = micros < 0;
        time_buffers[j].day =
          static_cast<unsigned int>(::llabs(micros / us_per_day));
        bindings[j].buffer_length = sizeof(MYSQL_TIME);
        bindings[j].buffer = &time_buffers[j];
      }
      break;
    case MY_INT64:
      if (INTEGER64(col)[i] == NA_INTEGER64) {
        missing = true;
        break;
      }
      bindings[j].buffer = &INTEGER64(col)[i];
      break;
    }
    is_null[j] = missing;
    if (!missing) {
      last_types[j] = types[j];
    }
  }

  mysql_stmt_bind_param(statement, &bindings[0]);

  i++;
  return true;
}

// Whether the row bound last has a NULL parameter
bool MariaBinding::has_null() const {
  return std::find(is_null.begin(), is_null.end(), true) != is_null.end();
}

// Whether the row bound last has a NULL character or blob parameter
bool MariaBinding::has_null_string() const {
  for (size_t j = 0; j < is_null.size(); ++j) {
    if (is_null[j] && (types[j] == MY_STR || types[j] == MY_RAW)) {
      return true;
    }
  }
  return false;
}

// Whether a parameter of init_binding() has another type
// than the last non-NULL value bound to it before
bool MariaBinding::type_changed() const {
  for (int j = 0; j < p; ++j) {
    if (last_types[j] >= 0 && last_types[j] != types[j]) {
      return true;
    }
  }
  return false;
}

void MariaBinding::binding_update(int j, enum_field_types type, int size) {
  bindings[j].buffer_length = size;
  bindings[j].buffer_type = type;
  bindings[j].is_null = &is_null[j];
}

void MariaBinding::clear_date_buffer(int j) {
  time_buffers[j].year = 0;
  time_buffers[j].month = 0;
  time_buffers[j].day = 0;
}

void MariaBinding::set_date_buffer(int j, const int date) {
  // https://howardhinnant.github.io/date_algorithms.html#civil_from_days
  const int date_0 = date + 719468;
  const int era = (date_0 >= 0 ? date_0 : date_0 - 146096) / 146097;
  const unsigned doe =
    static_cast<unsigned>(date_0 - era * 146097);  // [0, 146096]
  const unsigned yoe =
    (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;  // [0, 399]
  const int y = static_cast<int>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);  // [0, 365]
  const unsigned mp = (5 * doy + 2) / 153;                       // [0, 11]
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;               // [1, 31]
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;                  // [1, 12]
  const unsigned yr = y + (m <= 2);

  // gmtime() fails for dates < 1970 on Windows

  time_buffers[j].year = yr;
  time_buffers[j].month = m;
  time_buffers[j].day = d;
}

void MariaBinding::clear_time_buffer(int j) {
  time_buffers[j].hour = 0;
  time_buffers[j].minute = 0;
  time_buffers[j].second = 0;
  time_buffers[j].second_part = 0;
  time_buffers[j].neg = 0;
}

void MariaBinding::set_time_buffer(int j, long long micros) {
  bool neg = false;
  if (micros < 0) {
    neg = true;
    micros = -micros;
  }
  const long long whole_seconds = micros / 1000000LL;
  const long long whole_minutes = whole_seconds / 60LL;

  time_buffers[j].hour = static_cast<unsigned int>(whole_minutes / 60LL);
  time_buffers[j].minute = static_cast<unsigned int>(whole_minutes % 60LL);
  time_buffers[j].second = static_cast<unsigned int>(whole_seconds % 60LL);
  time_buffers[j].second_part = static_cast<unsigned long>(micros % 1000000LL);
  time_buffers[j].neg = neg;
}
