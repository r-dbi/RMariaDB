#ifndef RMARIADB_MARIA_CHUNK_H
#define RMARIADB_MARIA_CHUNK_H

#include <boost/cstdint.hpp>
#include <boost/noncopyable.hpp>
#include <boost/shared_ptr.hpp>

#include <string>
#include <vector>

#include "MariaTypes.h"

// Metadata of one result column,
// copied from the MYSQL_FIELD so that it outlives the statement.
struct MariaColumnInfo {
  std::string name;
  enum_field_types field_type;
  unsigned int flags;
  unsigned long length;
  unsigned int decimals;
  unsigned int charsetnr;
  MariaFieldType type;
};

// One fetched chunk of a result set, held in client memory.
//
// Each column keeps one byte per row for NULL (1 means NULL)
// and either a fixed-width buffer with the bytes as bound
// (4 or 8 bytes, or a MYSQL_TIME)
// or a variable-length byte buffer with n + 1 offsets.
// Rows that are NULL take `width` zero bytes in the fixed-width buffer
// and an empty range in the variable-length buffer.
//
// The chunk does not create or touch any R object,
// and it is never modified after the fetch that filled it.
class MariaChunk : boost::noncopyable {
public:
  struct Column {
    MariaColumnInfo info;
    size_t width;  // 0 for variable-length columns
    std::vector<uint8_t> nulls;
    std::vector<unsigned char> fixed;
    std::vector<unsigned char> var;
    std::vector<uint64_t> offsets;
  };

  explicit MariaChunk(const std::vector<MariaColumnInfo>& info);

  // Metadata ------------------------------------------------------------------
  int n_cols() const;
  size_t n_rows() const;
  const MariaColumnInfo& info(int j) const;
  MariaFieldType type(int j) const;

  // Storage -------------------------------------------------------------------
  bool is_var(int j) const;
  size_t width(int j) const;
  const uint8_t* nulls(int j) const;
  const unsigned char* fixed_data(int j) const;
  const unsigned char* var_data(int j) const;
  const uint64_t* offsets(int j) const;

  bool is_null(int j, size_t i) const;
  const unsigned char* fixed_cell(int j, size_t i) const;
  const unsigned char* var_cell(int j, size_t i) const;
  size_t var_cell_length(int j, size_t i) const;

  // Conversion to R values, as the column types promise them ----------------
  // Integer columns, and 64-bit integers with NA where they do not fit
  int value_int(int j, size_t i) const;
  int value_bool(int j, size_t i) const;
  // Numbers, dates and times; 64-bit integers are rounded to a double
  double value_real(int j, size_t i) const;
  // A signed 64-bit integer as integer64, NA for NULL
  double value_integer64(int j, size_t i) const;
  // A 64-bit integer as exact decimal text, empty for NULL
  std::string value_decimal(int j, size_t i) const;
  // The stored 64-bit integer of a non-NULL cell
  int64_t value_int64(int j, size_t i) const;
  uint64_t value_uint64(int j, size_t i) const;

  // Appending, used only while filling the chunk ------------------------------
  void reserve(size_t n);
  void append_null(int j);
  void append_fixed(int j, const void* data);
  // Returns where to write `length` bytes,
  // valid until the next append to the same column.
  unsigned char* append_var(int j, size_t length);
  void finish_row();

private:
  std::vector<Column> columns_;
  size_t n_rows_;
};

typedef boost::shared_ptr<MariaChunk> MariaChunkPtr;

size_t maria_type_width(MariaFieldType type);

#endif  // RMARIADB_MARIA_CHUNK_H
