#ifndef RMARIADB_MARIA_CHUNK_H
#define RMARIADB_MARIA_CHUNK_H

#include <boost/cstdint.hpp>
#include <boost/noncopyable.hpp>
#include <boost/shared_ptr.hpp>

#include <string>
#include <vector>

#include "MariaRowSink.h"
#include "MariaTypes.h"

// Metadata of one result column, as MariaRowSink::begin() receives it
struct MariaColumnInfo {
  std::string name;
  MariaFieldType type;
  MariaFieldInfo field;
};

// One fetched chunk of a result set, held in client memory.
//
// Each column keeps one byte per row for NULL (1 means NULL)
// and either a fixed-width buffer
// (4 or 8 bytes as MariaRowView returns them, or a MYSQL_TIME)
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

  // `fields` may be empty, for a statement without result columns
  MariaChunk(
    const std::vector<std::string>& names,
    const std::vector<MariaFieldType>& types,
    const std::vector<MariaFieldInfo>& fields
  );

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
  int value_int(int j, size_t i) const;
  int value_bool(int j, size_t i) const;
  double value_real(int j, size_t i) const;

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
