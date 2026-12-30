#ifndef RMARIADB_MARIACHUNKSINK_H
#define RMARIADB_MARIACHUNKSINK_H

#include "MariaChunk.h"
#include "MariaRowSink.h"

// Row sink that collects the fetched rows into a MariaChunk,
// what dbFetch() returns as a data frame of ALTREP columns.
// Appending creates no R objects, get_data() does after the fetch.
class MariaChunkSink : public MariaRowSink {
  const int n_max_;
  std::vector<std::string> names_;
  std::vector<MariaFieldType> types_;
  MariaChunkPtr chunk_;

public:
  explicit MariaChunkSink(int n_max);

  // MariaRowSink
  void begin(
    const std::vector<std::string>& names,
    const std::vector<MariaFieldType>& types,
    const std::vector<MariaFieldInfo>& fields
  );
  void append(MariaRowView& row);
  int remaining() const;

  cpp11::list get_data();
};

#endif  // RMARIADB_MARIACHUNKSINK_H
