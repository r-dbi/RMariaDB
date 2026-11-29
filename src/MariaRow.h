#ifndef __RMARIADB_MARIA_ROW__
#define __RMARIADB_MARIA_ROW__

#include <boost/core/noncopyable.hpp>
#include <boost/container/vector.hpp>
#include <boost/cstdint.hpp>

#include "MariaTypes.h"

class MariaChunk;
struct MariaColumnInfo;

class MariaRow : public boost::noncopyable {
  MYSQL_STMT* pStatement_;

  int n_;
  std::vector<MYSQL_BIND> bindings_;

  std::vector<MariaFieldType> types_;
  std::vector<std::vector<unsigned char> > buffers_;
  std::vector<unsigned long> lengths_;
  boost::container::vector<my_bool> nulls_, errors_;

public:
  MariaRow();
  ~MariaRow();

public:
  void setup(MYSQL_STMT* pStatement, const std::vector<MariaColumnInfo>& info);
  // Appends the current row, after a successful mysql_stmt_fetch().
  void append_to(MariaChunk& chunk);

private:
  bool is_null(int j);
  void fetch_buffer(int j, unsigned char* dest, unsigned long length);
};

#endif
