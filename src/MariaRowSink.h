#ifndef RMARIADB_MARIAROWSINK_H
#define RMARIADB_MARIAROWSINK_H

#include <string>
#include <vector>

#include "MariaRow.h"
#include "MariaTypes.h"

// The members of a MYSQL_FIELD that a sink may need beyond the R type,
// copied so that no pointer into the client library's metadata escapes.
struct MariaFieldInfo {
  enum_field_types type;
  unsigned int flags;
  unsigned long length;
  unsigned int decimals;
  unsigned int charsetnr;
};

// Receives the rows that MariaResultPrep::fetch_into() reads from the server.
// The fetch loop owns the statement and the bound result buffers;
// a sink only reads them through a MariaRowView.
//
// fetch_into() checks that the query is bound and calls begin() once.
// Then, while remaining() is not 0,
// it fetches the next row with step() and passes it to append(),
// moving on to the next parameter set when a set has no more rows.
// remaining() is checked before each fetch,
// so a full sink never causes a row to be fetched and dropped.
// fetch_into() checks for user interrupts every 1024 rows,
// so a sink does not check for them itself.
//
// A sink may throw a C++ exception, but must not longjmp past C++ objects:
// call R through cpp11 or cpp11::unwind_protect().
// MariaDataFrameSink is the known exception:
// it inherits the direct R API calls of the code before the sink,
// such as Rf_mkCharLenCE() and Rf_allocVector(),
// so an embedded NUL or an out-of-memory error longjmps past the sink and fetch_into().
// That is to be addressed separately.
// After a throw, the caller of fetch_into() discards the sink.
// The client library has fetched the row before append() runs,
// so if append() throws, that row counts as fetched and is lost:
// the next fetch continues with the row after it.
// If step() or the interrupt check throws,
// the rows appended in that call count as fetched and are lost with the sink.
class MariaRowSink {
public:
  virtual ~MariaRowSink() {}

  // Called once per fetch_into(), before the first append(),
  // also for a query without rows or a statement without columns.
  // `names` and `types` are the columns as RMariaDB reads them.
  // `fields` is the result metadata cached at send_query() or at the first dbBind()
  // (after execute for a query without parameters),
  // for a placeholder column such as `SELECT ? AS x`
  // from the first parameter set of the last dbBind(),
  // see MariaResultPrep::update_metadata().
  // For a parameterised query whose metadata only appears after execute(),
  // begin() receives empty vectors.
  // The columns are final then:
  // a later parameter set with other types fails in step().
  // The arguments refer to the live cache of the result,
  // so the sink copies what it needs here and keeps no reference.
  virtual void begin(
    const std::vector<std::string>& /* names */,
    const std::vector<MariaFieldType>& /* types */,
    const std::vector<MariaFieldInfo>& /* fields */
  ) {}

  // Called once for every fetched row.
  // `row` is valid only during the call,
  // so the sink copies what it needs and keeps no pointer into it.
  // It is not const because value_bytes() fetches into its buffers.
  virtual void append(MariaRowView& row) = 0;

  // Rows the sink still accepts, -1 for unbounded.
  // This is the only limit of the fetch loop, which stops when it returns 0.
  virtual int remaining() const = 0;
};

#endif  // RMARIADB_MARIAROWSINK_H
