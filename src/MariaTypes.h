#ifndef __RMARIADB_MARIA_TYPES__
#define __RMARIADB_MARIA_TYPES__

enum MariaFieldType {
  MY_INT32,
  MY_INT64,  // output only
  MY_DBL,
  MY_STR,
  MY_DATE,
  MY_DATE_TIME,
  MY_TIME,
  MY_RAW,
  MY_LGL,     // for BIT(1)
  MY_UINT32,  // INT UNSIGNED, output only
  MY_UINT64   // BIGINT UNSIGNED, output only
};

// The R type of 64-bit integer columns, the `bigint` argument of dbConnect()
enum MariaBigint {
  BIGINT_INTEGER64,
  BIGINT_INTEGER,
  BIGINT_NUMERIC,
  BIGINT_CHARACTER
};

MariaBigint bigint_from_string(const std::string& bigint);

MariaFieldType variable_type_from_field_type(
  enum_field_types type,
  bool binary,
  bool length1,
  bool is_unsigned
);
std::string type_name(
  MariaFieldType type,
  MariaBigint bigint = BIGINT_INTEGER64
);
// The SEXPTYPE of a fetched column,
// INT64SXP for integer64 columns built eagerly.
SEXPTYPE type_sexp(MariaFieldType type, MariaBigint bigint = BIGINT_INTEGER64);
// Whether the R type of a 64-bit integer column is integer64.
bool type_is_integer64(MariaFieldType type, MariaBigint bigint);

std::string r_class(const cpp11::sexp& x);
MariaFieldType variable_type_from_object(const cpp11::sexp& type);

#endif
