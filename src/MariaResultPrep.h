#ifndef __RMARIADB_MARIA_RESULT_PREP__
#define __RMARIADB_MARIA_RESULT_PREP__

#include <boost/noncopyable.hpp>
#include <boost/shared_ptr.hpp>

#include "MariaBinding.h"
#include "MariaResultImpl.h"
#include "MariaRow.h"
#include "MariaRowSink.h"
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
  bool is_statement_;
  std::string sql_;

  std::vector<MariaFieldType> types_;
  std::vector<std::string> names_;
  std::vector<MariaFieldInfo> fields_;
  // See update_metadata():
  // columns of type NULL at prepare time,
  std::vector<bool> unknown_types_;
  // the types at prepare time,
  std::vector<MariaFieldType> prepare_types_;
  // columns that keep their type from prepare time for this binding,
  std::vector<bool> prepare_typed_;
  // and the type of each column in the current parameter set
  // if it differs and the column may only hold NULL values, else -1
  std::vector<int> null_only_types_;
  MariaBinding bindingInput_;
  MariaRow bindingOutput_;

public:
  MariaResultPrep(const DbConnectionPtr& pConn, bool is_statement = false);
  ~MariaResultPrep();

public:
  virtual void send_query(const std::string& sql);
  virtual void close();

  virtual void bind(const cpp11::list& params);

  virtual cpp11::list get_column_info();

  virtual cpp11::list fetch(int n_max = -1);
  void fetch_into(MariaRowSink& sink);

  virtual int n_rows_affected();
  virtual int n_rows_fetched();
  virtual bool complete() const;

public:
  class UnsupportedPS : public std::exception {};

private:
  void execute();
  void reprepare();
  void set_prepare_types();
  void NORET type_mismatch(int i, MariaFieldType type);

  bool has_result() const;
  bool step();
  bool fetch_row();
  // Fails if close() has run, as from R code called during a fetch.
  void check_open() const;
  void NORET throw_error();

private:
  void cache_metadata();
  void update_metadata(bool first_set);
};

#endif
