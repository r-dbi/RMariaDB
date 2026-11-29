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

MariaChunk::MariaChunk(
  const std::vector<std::string>& names,
  const std::vector<MariaFieldType>& types,
  const std::vector<MariaFieldInfo>& fields
)
    : columns_(types.size()), n_rows_(0) {
  for (size_t j = 0; j < types.size(); ++j) {
    Column& col = columns_[j];
    col.info.name = names[j];
    col.info.type = types[j];
    col.info.field = j < fields.size() ? fields[j] : MariaFieldInfo();
    col.width = maria_type_width(types[j]);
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
  // Stored as the int of MariaRowView::value_bool()
  int value;
  memcpy(&value, fixed_cell(j, i), sizeof(value));
  return value;
}

// The arithmetic of the data frame sink that the chunk store replaced,
// so that the values are bit for bit the same.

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

static MYSQL_TIME cell_time(const unsigned char* cell) {
  MYSQL_TIME t;
  memcpy(&t, cell, sizeof(t));
  return t;
}

static double value_time(const MYSQL_TIME& mytime) {
  return (static_cast<bool>(mytime.neg) ? -1.0 : 1.0) *
         (static_cast<double>(mytime.hour) * 3600.0 +
          static_cast<double>(mytime.minute) * 60.0 +
          static_cast<double>(mytime.second) +
          static_cast<double>(mytime.second_part) / 1000000.0);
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
    return value_date(cell_time(cell));
  case MY_DATE_TIME:
    return value_date_time(cell_time(cell));
  case MY_TIME:
    return value_time(cell_time(cell));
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
