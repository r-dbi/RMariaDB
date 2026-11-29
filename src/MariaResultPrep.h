#ifndef __RMARIADB_MARIA_RESULT_PREP__
#define __RMARIADB_MARIA_RESULT_PREP__

#include <boost/noncopyable.hpp>
#include <boost/shared_ptr.hpp>

#include "MariaBinding.h"
#include "MariaChunk.h"
#include "MariaResultImpl.h"
#include "MariaRow.h"
#include "MariaTypes.h"
#include "MariaUtils.h"

class DbConnection;
typedef boost::shared_ptr<DbConnection> DbConnectionPtr;

class MariaResultPrep : boost::noncopyable, public MariaResultImpl {
  DbConnectionPtr pConn_;

  MYSQL_STMT* pStatement_;
  MYSQL_RES* pSpec_;
  uint64_t rowsAffected_, rowsFetched_;

  int nCols_, nParams_;
  bool bound_, complete_;
  // Whether names, types and the output binding are set up
  bool output_ready_;
  bool is_statement_;

  std::vector<MariaFieldType> types_;
  std::vector<std::string> names_;
  // Column metadata for the chunks, kept in sync with types_
  std::vector<MariaColumnInfo> info_;
  // Columns whose type is unknown at prepare time, see update_metadata()
  std::vector<bool> unknown_types_;
  MariaBinding bindingInput_;
  MariaRow bindingOutput_;

public:
  MariaResultPrep(const DbConnectionPtr& pConn, bool is_statement = false);
  ~MariaResultPrep();

public:
  virtual void send_query(const std::string& sql);
  virtual void close();

  virtual void bind(const cpp11::list& params);

  virtual cpp11::list get_column_info(MariaBigint bigint);

  virtual cpp11::list fetch(int n_max, MariaBigint bigint);

  // Fetches up to n_max rows (all for n_max < 0) without creating R objects.
  MariaChunkPtr fetch_chunk(int n_max = -1);

  virtual int n_rows_affected();
  virtual int n_rows_fetched();
  virtual bool complete() const;

public:
  class UnsupportedPS : public std::exception {};

private:
  void execute();

  bool has_result() const;
  bool step();
  bool fetch_row();
  void NORET throw_error();

private:
  void cache_metadata();
  void update_metadata(bool first_set);
};

#endif
