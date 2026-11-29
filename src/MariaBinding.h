#ifndef __RMARIADB_MARIA_BINDING__
#define __RMARIADB_MARIA_BINDING__

#include <vector>
#include <boost/container/vector.hpp>
#include <boost/noncopyable.hpp>
#include "MariaTypes.h"

class MariaBinding : public boost::noncopyable {
  MYSQL_STMT* statement;
  cpp11::list params;

  int p;
  R_xlen_t i, n_rows;
  std::vector<MYSQL_BIND> bindings;
  boost::container::vector<my_bool> is_null;
  std::vector<MariaFieldType> types;
  std::vector<MYSQL_TIME> time_buffers;
  // The type of the last non-NULL value bound to each parameter,
  // -1 before the first one, see type_changed()
  std::vector<int> last_types;

public:
  MariaBinding();
  ~MariaBinding();

public:
  void setup(MYSQL_STMT* statement_);

  void init_binding(const cpp11::list& params);
  bool bind_next_row();
  bool has_null() const;
  bool has_null_string() const;
  bool type_changed() const;

private:
  void binding_update(int j, enum_field_types type, int size);

  void clear_date_buffer(int j);
  void set_date_buffer(int j, int date);
  void clear_time_buffer(int j);
  void set_time_buffer(int j, long long micros);
};

#endif
