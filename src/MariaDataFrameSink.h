#ifndef RMARIADB_MARIADATAFRAMESINK_H
#define RMARIADB_MARIADATAFRAMESINK_H

#include "MariaRowSink.h"

// Row sink that collects the fetched rows into a data frame,
// what dbFetch() returns.
// With n_max < 0, it starts with 100 rows and doubles as needed.
class MariaDataFrameSink : public MariaRowSink {
  const int n_max_;
  // Rows allocated in out_ and rows appended
  int n_, i_;
  std::vector<MariaFieldType> types_;
  cpp11::list out_;

public:
  explicit MariaDataFrameSink(int n_max);

  // MariaRowSink
  void begin(
    const std::vector<std::string>& names,
    const std::vector<MariaFieldType>& types,
    const std::vector<MariaFieldInfo>& fields
  );
  void append(MariaRowView& row);
  int remaining() const;

  cpp11::list get_data();

private:
  void set_value(SEXP x, MariaRowView& row, int j);
};

#endif  // RMARIADB_MARIADATAFRAMESINK_H
