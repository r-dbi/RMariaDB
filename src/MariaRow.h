#ifndef __RMARIADB_MARIA_ROW__
#define __RMARIADB_MARIA_ROW__

#include <boost/core/noncopyable.hpp>
#include <boost/container/vector.hpp>
#include <boost/cstdint.hpp>

#include "MariaTypes.h"

// Read access to the current row of a prepared statement,
// in the result buffers that MariaRow::setup() binds.
// MariaResultPrep::fetch_into() passes it to MariaRowSink::append().
// It is valid only during that call:
// the next mysql_stmt_fetch() overwrites the buffers.
// A sink reads the values through this class only,
// it never calls the client library itself.
class MariaRowView : public boost::noncopyable {
protected:
  MYSQL_STMT* pStatement_;

  int n_;
  std::vector<MYSQL_BIND> bindings_;

  std::vector<MariaFieldType> types_;
  std::vector<std::vector<unsigned char> > buffers_;
  std::vector<unsigned long> lengths_;
  boost::container::vector<my_bool> nulls_, errors_;

  MariaRowView();
  ~MariaRowView();

public:
  int ncols() const {
    return n_;
  }
  // The type the column is bound as, which selects the accessor below
  MariaFieldType type(int j) const {
    return types_[j];
  }
  bool is_null(int j) const {
    return nulls_[j] == 1;
  }

  // Fixed-width values ------------------------------------------------------
  // Unspecified for a NULL value, check is_null() first.

  // MY_INT32
  int value_int(int j) const {
    return *((const int*)&buffers_[j][0]);
  }
  // MY_INT64
  int64_t value_int64(int j) const {
    return *((const int64_t*)&buffers_[j][0]);
  }
  // MY_DBL
  double value_double(int j) const {
    return *((const double*)&buffers_[j][0]);
  }
  // MY_LGL, a BIT(1) value
  bool value_bool(int j) const {
    return value_int(j) == 1;
  }
  // MY_DATE, MY_DATE_TIME, MY_TIME,
  // including zero and partial zero dates as the server sends them
  const MYSQL_TIME& value_mysql_time(int j) const {
    return *((const MYSQL_TIME*)&buffers_[j][0]);
  }

  // Variable-width values (MY_STR, MY_RAW) ---------------------------------

  // The length of the value in bytes
  unsigned long value_length(int j) const {
    return lengths_[j];
  }
  // The value_length() bytes of the value,
  // fetched from the client library on each call.
  // The pointer is valid until the next value_bytes() on the same column or the next fetch,
  // and may be NULL for an empty value.
  // Strings are not NUL-terminated.
  const unsigned char* value_bytes(int j);

private:
  // Today the buffer of a string or blob column is empty when bound,
  // and each value is fetched again in full.
  // Another buffer strategy, such as a fixed-size bound buffer
  // with a refetch of longer values only,
  // changes this function, value_bytes() and setup() only.
  void fetch_buffer(int j);
};

// Owns the result buffers of a prepared statement and binds them.
class MariaRow : public MariaRowView {
public:
  MariaRow();
  ~MariaRow();

public:
  void setup(MYSQL_STMT* pStatement, const std::vector<MariaFieldType>& types);
};

#endif
