#include "pch.h"

#include <cstring>

#include "MariaChunk.h"
#include "MariaUtils.h"
#include "integer64.h"

size_t maria_type_width(MariaFieldType type) {
  switch (type) {
  case MY_INT32:
  case MY_LGL:
    return 4;
  case MY_INT64:
  case MY_DBL:
    return 8;
  case MY_DATE:
  case MY_DATE_TIME:
  case MY_TIME:
    return sizeof(MYSQL_TIME);
  case MY_STR:
  case MY_RAW:
    return 0;
  }
  throw std::runtime_error("Invalid type");
}

MariaChunk::MariaChunk(const std::vector<MariaColumnInfo>& info)
    : columns_(info.size()), n_rows_(0) {
  for (size_t j = 0; j < info.size(); ++j) {
    Column& col = columns_[j];
    col.info = info[j];
    col.width = maria_type_width(info[j].type);
    if (col.width == 0) {
      col.offsets.push_back(0);
    }
  }
}

// Metadata --------------------------------------------------------------------

int MariaChunk::n_cols() const {
  return static_cast<int>(columns_.size());
}

size_t MariaChunk::n_rows() const {
  return n_rows_;
}

const MariaColumnInfo& MariaChunk::info(int j) const {
  return columns_[j].info;
}

MariaFieldType MariaChunk::type(int j) const {
  return columns_[j].info.type;
}

// Storage ---------------------------------------------------------------------

bool MariaChunk::is_var(int j) const {
  return columns_[j].width == 0;
}

size_t MariaChunk::width(int j) const {
  return columns_[j].width;
}

const uint8_t* MariaChunk::nulls(int j) const {
  return columns_[j].nulls.data();
}

const unsigned char* MariaChunk::fixed_data(int j) const {
  return columns_[j].fixed.data();
}

const unsigned char* MariaChunk::var_data(int j) const {
  return columns_[j].var.data();
}

const uint64_t* MariaChunk::offsets(int j) const {
  return columns_[j].offsets.data();
}

bool MariaChunk::is_null(int j, size_t i) const {
  return columns_[j].nulls[i] != 0;
}

const unsigned char* MariaChunk::fixed_cell(int j, size_t i) const {
  const Column& col = columns_[j];
  return col.fixed.data() + i * col.width;
}

const unsigned char* MariaChunk::var_cell(int j, size_t i) const {
  const Column& col = columns_[j];
  return col.var.data() + col.offsets[i];
}

size_t MariaChunk::var_cell_length(int j, size_t i) const {
  const Column& col = columns_[j];
  return static_cast<size_t>(col.offsets[i + 1] - col.offsets[i]);
}

// Conversion ------------------------------------------------------------------

int MariaChunk::value_int(int j, size_t i) const {
  if (is_null(j, i)) {
    return NA_INTEGER;
  }
  int value;
  memcpy(&value, fixed_cell(j, i), sizeof(value));
  return value;
}

int MariaChunk::value_bool(int j, size_t i) const {
  if (is_null(j, i)) {
    return NA_LOGICAL;
  }
  // BIT(1) is bound as a BLOB buffer, the server writes one byte.
  // Reading only that byte does not depend on endianness.
  return static_cast<int>(fixed_cell(j, i)[0] == 1);
}

// Zero and partial zero dates are not valid dates
static bool is_zero_date(const MYSQL_TIME* t) {
  return t->year == 0 || t->month == 0 || t->day == 0;
}

static double time_of_day(const MYSQL_TIME* t) {
  return static_cast<double>(t->hour) * 3600.0 +
         static_cast<double>(t->minute) * 60.0 +
         static_cast<double>(t->second) +
         static_cast<double>(t->second_part) / 1000000.0;
}

double MariaChunk::value_real(int j, size_t i) const {
  const MariaFieldType type = columns_[j].info.type;

  if (is_null(j, i)) {
    if (type == MY_INT64) {
      const int64_t na = NA_INTEGER64;
      double value;
      memcpy(&value, &na, sizeof(value));
      return value;
    }
    return NA_REAL;
  }

  const unsigned char* cell = fixed_cell(j, i);

  switch (type) {
  case MY_INT64:
  case MY_DBL:
    {
      // integer64 keeps the bits of the int64_t in the double
      double value;
      memcpy(&value, cell, sizeof(value));
      return value;
    }
  case MY_DATE:
    {
      MYSQL_TIME t;
      memcpy(&t, cell, sizeof(t));
      if (is_zero_date(&t)) {
        return NA_REAL;
      }
      return static_cast<double>(days_from_civil(t.year, t.month, t.day));
    }
  case MY_DATE_TIME:
    {
      MYSQL_TIME t;
      memcpy(&t, cell, sizeof(t));
      if (is_zero_date(&t)) {
        return NA_REAL;
      }
      const int days = days_from_civil(t.year, t.month, t.day);
      return static_cast<double>(days) * 86400.0 + time_of_day(&t);
    }
  case MY_TIME:
    {
      MYSQL_TIME t;
      memcpy(&t, cell, sizeof(t));
      return (static_cast<bool>(t.neg) ? -1.0 : 1.0) * time_of_day(&t);
    }
  default:
    return NA_REAL;
  }
}

// Appending -------------------------------------------------------------------

void MariaChunk::reserve(size_t n) {
  for (size_t j = 0; j < columns_.size(); ++j) {
    Column& col = columns_[j];
    col.nulls.reserve(n);
    if (col.width == 0) {
      col.offsets.reserve(n + 1);
    } else {
      col.fixed.reserve(n * col.width);
    }
  }
}

void MariaChunk::append_null(int j) {
  Column& col = columns_[j];
  col.nulls.push_back(1);
  if (col.width == 0) {
    col.offsets.push_back(col.offsets.back());
  } else {
    col.fixed.resize(col.fixed.size() + col.width);
  }
}

void MariaChunk::append_fixed(int j, const void* data) {
  Column& col = columns_[j];
  col.nulls.push_back(0);
  const unsigned char* bytes = static_cast<const unsigned char*>(data);
  col.fixed.insert(col.fixed.end(), bytes, bytes + col.width);
}

unsigned char* MariaChunk::append_var(int j, size_t length) {
  Column& col = columns_[j];
  col.nulls.push_back(0);
  const size_t start = col.var.size();
  col.var.resize(start + length);
  col.offsets.push_back(start + length);
  return col.var.data() + start;
}

void MariaChunk::finish_row() {
  ++n_rows_;
}
