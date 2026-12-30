#include "pch.h"

#include <algorithm>
#include <cstring>

#include "MariaAltrep.h"
#include "MariaChunkSink.h"
#include "MariaUtils.h"

MariaChunkSink::MariaChunkSink(int n_max) : n_max_(n_max) {}

void MariaChunkSink::begin(
  const std::vector<std::string>& names,
  const std::vector<MariaFieldType>& types,
  const std::vector<MariaFieldInfo>& /* fields */
) {
  names_ = names;
  types_ = types;
  chunk_.reset(new MariaChunk(names, types));
  // Capped, so that a large n does not allocate for rows that never come;
  // the buffers grow as needed beyond that.
  chunk_->reserve(n_max_ < 0 ? 100 : std::min(n_max_, 1024));
}

void MariaChunkSink::append(MariaRowView& row) {
  MariaChunk& chunk = *chunk_;
  const int p = static_cast<int>(types_.size());

  for (int j = 0; j < p; ++j) {
    if (row.is_null(j)) {
      chunk.append_null(j);
      continue;
    }

    switch (types_[j]) {
    case MY_INT32:
      {
        const int value = row.value_int(j);
        chunk.append_fixed(j, &value);
        break;
      }
    case MY_LGL:
      {
        const int value = static_cast<int>(row.value_bool(j));
        chunk.append_fixed(j, &value);
        break;
      }
    case MY_INT64:
      {
        const int64_t value = row.value_int64(j);
        chunk.append_fixed(j, &value);
        break;
      }
    case MY_DBL:
      {
        const double value = row.value_double(j);
        chunk.append_fixed(j, &value);
        break;
      }
    case MY_DATE:
    case MY_DATE_TIME:
    case MY_TIME:
      chunk.append_fixed(j, &row.value_mysql_time(j));
      break;
    case MY_STR:
    case MY_RAW:
      {
        const unsigned char* data = row.value_bytes(j);
        const size_t length = row.value_length(j);
        if (types_[j] == MY_STR && length > 0 &&
            memchr(data, 0, length) != NULL) {
          // R strings cannot hold NUL: fail during the fetch, as before,
          // with R's own message, rather than on access to the column.
          cpp11::safe[Rf_mkCharLenCE](
            reinterpret_cast<const char*>(data),
            static_cast<int>(length),
            CE_UTF8
          );
        }
        unsigned char* dest = chunk.append_var(j, length);
        if (length > 0) {
          memcpy(dest, data, length);
        }
        break;
      }
    }
  }

  chunk.finish_row();
}

int MariaChunkSink::remaining() const {
  if (n_max_ < 0) {
    return -1;
  }
  const int n = chunk_ ? static_cast<int>(chunk_->n_rows()) : 0;
  return std::max(n_max_ - n, 0);
}

cpp11::list MariaChunkSink::get_data() {
  // As before the row sinks, a fetch of zero rows sets up no S3 classes
  if (n_max_ == 0) {
    return df_create(types_, names_, 0);
  }

  // The data frame holds the only references to the chunk,
  // so it is released when the last column is.
  return df_from_chunk(chunk_);
}
