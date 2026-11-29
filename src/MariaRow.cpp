#include "pch.h"

#include "MariaRow.h"
#include "MariaTypes.h"
#include "MariaChunk.h"

#include <cstring>

MariaRow::MariaRow() : pStatement_(NULL), n_(0) {}

MariaRow::~MariaRow() {}

void MariaRow::setup(
  MYSQL_STMT* pStatement,
  const std::vector<MariaColumnInfo>& info
) {
  pStatement_ = pStatement;
  n_ = static_cast<int>(info.size());
  types_.resize(n_);
  for (int j = 0; j < n_; ++j) {
    types_[j] = info[j].type;
  }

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
    case MY_UINT32:
      bindings_[j].buffer_type = MYSQL_TYPE_LONG;
      buffers_[j].resize(4);
      break;
    case MY_INT64:
    case MY_UINT64:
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
      buffers_[j].resize(0);
      // buffers might be arbitrary length, so leave size and use
      // alternative strategy: see fetch_buffer() for details
      break;
    case MY_RAW:
      bindings_[j].buffer_type = MYSQL_TYPE_BLOB;
      buffers_[j].resize(0);
      // buffers might be arbitrary length, so leave size and use
      // alternative strategy: see fetch_buffer() for details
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
      bindings_[j].buffer = buffers_[j].data();
    } else {
      bindings_[j].buffer = NULL;
    }
    bindings_[j].length = &lengths_[j];
    bindings_[j].is_null = &nulls_[j];
    // The client library converts integers by the signedness of the column,
    // the flag of the binding is used for its overflow checks.
    bindings_[j].is_unsigned = (info[j].flags & UNSIGNED_FLAG) != 0;
    bindings_[j].error = &errors_[j];
  }

  if (mysql_stmt_bind_result(pStatement, &bindings_[0]) != 0) {
    cpp11::stop("Error binding result: %s", mysql_stmt_error(pStatement));
  }
}

bool MariaRow::is_null(int j) {
  return nulls_[j] == 1;
}

void MariaRow::append_to(MariaChunk& chunk) {
  for (int j = 0; j < n_; ++j) {
    if (is_null(j)) {
      chunk.append_null(j);
      continue;
    }

    switch (types_[j]) {
    case MY_STR:
    case MY_RAW:
      {
        const unsigned long length = lengths_[j];
        unsigned char* dest = chunk.append_var(j, length);
        fetch_buffer(j, dest, length);
        if (types_[j] == MY_STR && memchr(dest, 0, length) != NULL) {
          // Raise the same "embedded nul" error as before,
          // at fetch time and not when the column is accessed.
          cpp11::safe[Rf_mkCharLenCE](
            reinterpret_cast<const char*>(dest),
            static_cast<int>(length),
            CE_UTF8
          );
        }
        break;
      }
    default:
      chunk.append_fixed(j, buffers_[j].data());
      break;
    }
  }
  chunk.finish_row();
}

void MariaRow::fetch_buffer(int j, unsigned char* dest, unsigned long length) {
  if (length == 0) {
    return;
  }

  bindings_[j].buffer = dest;
  bindings_[j].buffer_length = length;

  int result = mysql_stmt_fetch_column(pStatement_, &bindings_[j], j, 0);

  // Reset buffer length to zero for next row
  bindings_[j].buffer = NULL;
  bindings_[j].buffer_length = 0;

  if (result != 0) {
    cpp11::stop("Error fetching buffer: %s", mysql_stmt_error(pStatement_));
  }
}
