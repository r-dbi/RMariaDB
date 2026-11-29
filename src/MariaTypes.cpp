#include "pch.h"
#include "MariaTypes.h"
#include "integer64.h"

bool all_raw(SEXP x);

MariaFieldType variable_type_from_field_type(
  enum_field_types type,
  bool binary,
  bool length1,
  bool is_unsigned
) {
  switch (type) {
  // Unsigned TINYINT, SMALLINT and MEDIUMINT fit into an R integer
  case MYSQL_TYPE_TINY:
  case MYSQL_TYPE_SHORT:
  case MYSQL_TYPE_INT24:
  case MYSQL_TYPE_YEAR:
    return MY_INT32;

  case MYSQL_TYPE_LONG:
    return is_unsigned ? MY_UINT32 : MY_INT32;

  case MYSQL_TYPE_LONGLONG:
    return is_unsigned ? MY_UINT64 : MY_INT64;

  case MYSQL_TYPE_DECIMAL:
  case MYSQL_TYPE_NEWDECIMAL:
  case MYSQL_TYPE_FLOAT:
  case MYSQL_TYPE_DOUBLE:
    return MY_DBL;
  case MYSQL_TYPE_TIMESTAMP:
  case MYSQL_TYPE_DATETIME:
  case MYSQL_TYPE_NEWDATE:
    return MY_DATE_TIME;
  case MYSQL_TYPE_DATE:
    return MY_DATE;
  case MYSQL_TYPE_TIME:
    return MY_TIME;
  case MYSQL_TYPE_BIT:
    if (length1) {
      return MY_LGL;
    }
    // fallthrough
  case MYSQL_TYPE_ENUM:
  case MYSQL_TYPE_STRING:
  case MYSQL_TYPE_VAR_STRING:
  case MYSQL_TYPE_VARCHAR:
    return binary ? MY_RAW : MY_STR;
  case 245:  // MYSQL_TYPE_JSON not defined in CentOS 7
    return MY_STR;
  case MYSQL_TYPE_BLOB:
  case MYSQL_TYPE_TINY_BLOB:
  case MYSQL_TYPE_MEDIUM_BLOB:
  case MYSQL_TYPE_LONG_BLOB:
    return binary ? MY_RAW : MY_STR;
  case MYSQL_TYPE_SET:
    return MY_STR;
  case MYSQL_TYPE_GEOMETRY:
    return MY_RAW;
  case MYSQL_TYPE_NULL:
    return MY_INT32;
  default:
    cpp11::warning("unrecognized field type %i imported as character", type);
    return MY_STR;
  }
}

MariaBigint bigint_from_string(const std::string& bigint) {
  if (bigint == "integer64") {
    return BIGINT_INTEGER64;
  }
  if (bigint == "integer") {
    return BIGINT_INTEGER;
  }
  if (bigint == "numeric") {
    return BIGINT_NUMERIC;
  }
  if (bigint == "character") {
    return BIGINT_CHARACTER;
  }
  cpp11::stop("Invalid value for `bigint`: %s", bigint.c_str());
}

// The type of a 64-bit integer column for a bigint value other than integer64
static MariaFieldType bigint_type(MariaBigint bigint) {
  switch (bigint) {
  case BIGINT_INTEGER:
    return MY_INT32;
  case BIGINT_CHARACTER:
    return MY_STR;
  default:
    return MY_DBL;
  }
}

bool type_is_integer64(MariaFieldType type, MariaBigint bigint) {
  return type == MY_INT64 && bigint == BIGINT_INTEGER64;
}

std::string type_name(MariaFieldType type, MariaBigint bigint) {
  switch (type) {
  case MY_INT32:
    return "integer";
  case MY_INT64:
    if (bigint == BIGINT_INTEGER64) {
      return "integer64";
    }
    return type_name(bigint_type(bigint));
  case MY_UINT32:
    return "double";
  case MY_UINT64:
    if (bigint == BIGINT_INTEGER64) {
      return "mariadb_uint64";
    }
    return type_name(bigint_type(bigint));
  case MY_DBL:
    return "double";
  case MY_STR:
    return "string";
  case MY_DATE:
    return "Date";
  case MY_DATE_TIME:
    return "POSIXct";
  case MY_TIME:
    return "hms";
  case MY_RAW:
    return "raw";
  case MY_LGL:
    return "logical";
  }
  throw std::runtime_error("Invalid typeName");
}

SEXPTYPE type_sexp(MariaFieldType type, MariaBigint bigint) {
  switch (type) {
  case MY_INT32:
    return INTSXP;
  case MY_INT64:
    if (bigint == BIGINT_INTEGER64) {
      return INT64SXP;
    }
    return type_sexp(bigint_type(bigint));
  case MY_UINT32:
    return REALSXP;
  case MY_UINT64:
    if (bigint == BIGINT_INTEGER64) {
      return REALSXP;
    }
    return type_sexp(bigint_type(bigint));
  case MY_DBL:
    return REALSXP;
  case MY_STR:
    return STRSXP;
  case MY_DATE:
    return REALSXP;
  case MY_DATE_TIME:
    return REALSXP;
  case MY_TIME:
    return REALSXP;
  case MY_RAW:
    return VECSXP;
  case MY_LGL:
    return LGLSXP;
  }
  throw std::runtime_error("Invalid typeSEXP");
}

std::string r_class(const cpp11::sexp& x) {
  cpp11::sexp klass_(x.attr("class"));
  std::string klass;
  if (klass_ == R_NilValue) {
    return "";
  }
  const auto klassv = cpp11::as_cpp<cpp11::strings>(klass_);
  return std::string(klassv[klassv.size() - 1]);
}

MariaFieldType variable_type_from_object(const cpp11::sexp& type) {
  const auto klass = r_class(type);

  switch (TYPEOF(type)) {
  case LGLSXP:
    return MY_LGL;
  case INTSXP:
    return MY_INT32;
  case REALSXP:
    if (klass == "Date") {
      return MY_DATE;
    }
    if (klass == "POSIXt") {
      return MY_DATE_TIME;
    }
    if (klass == "difftime") {
      return MY_TIME;
    }
    if (klass == "integer64") {
      return MY_INT64;
    }
    return MY_DBL;
  case STRSXP:
    return MY_STR;
  case VECSXP:
    if (klass == "blob") {
      return MY_RAW;
    }
    if (all_raw(type)) {
      return MY_RAW;
    }
    break;
  }

  cpp11::stop("Unsupported column type %s", Rf_type2char(TYPEOF(type)));
  return MY_STR;
}

bool all_raw(SEXP x) {
  cpp11::list xx(x);
  for (R_xlen_t i = 0; i < xx.size(); ++i) {
    switch (TYPEOF(xx[i])) {
    case RAWSXP:
    case NILSXP:
      break;

    default:
      return false;
    }
  }
  return true;
}
