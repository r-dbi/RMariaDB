#include "pch.h"

#include <Rversion.h>

#include <cstring>

#include "MariaAltrep.h"
#include "MariaUtils.h"

// ALTLOGICAL and R_altrep_inherits() need R >= 3.6.0.
// Older versions get plain vectors, built eagerly from the chunk.
#if defined(R_VERSION) && R_VERSION >= R_Version(3, 6, 0)
#define RMARIADB_HAS_ALTREP 1
#include <R_ext/Altrep.h>
#endif

// Eager conversion ------------------------------------------------------------

// Converts column j of the chunk to a plain R vector.
// Called from ALTREP methods, so it must not throw C++ exceptions.
// The chunk is not R memory, so its buffers do not move during allocation.
static SEXP chunk_column_materialize(const MariaChunk* chunk, int j) {
  const R_xlen_t n = static_cast<R_xlen_t>(chunk->n_rows());
  SEXP out = R_NilValue;

  switch (chunk->type(j)) {
  case MY_INT32:
    {
      out = PROTECT(Rf_allocVector(INTSXP, n));
      int* p = INTEGER(out);
      for (R_xlen_t i = 0; i < n; ++i) {
        p[i] = chunk->value_int(j, i);
      }
      break;
    }
  case MY_LGL:
    {
      out = PROTECT(Rf_allocVector(LGLSXP, n));
      int* p = LOGICAL(out);
      for (R_xlen_t i = 0; i < n; ++i) {
        p[i] = chunk->value_bool(j, i);
      }
      break;
    }
  case MY_INT64:
  case MY_DBL:
  case MY_DATE:
  case MY_DATE_TIME:
  case MY_TIME:
    {
      out = PROTECT(Rf_allocVector(REALSXP, n));
      double* p = REAL(out);
      for (R_xlen_t i = 0; i < n; ++i) {
        p[i] = chunk->value_real(j, i);
      }
      break;
    }
  case MY_STR:
    {
      out = PROTECT(Rf_allocVector(STRSXP, n));
      for (R_xlen_t i = 0; i < n; ++i) {
        if (chunk->is_null(j, i)) {
          SET_STRING_ELT(out, i, NA_STRING);
          continue;
        }
        const int len = static_cast<int>(chunk->var_cell_length(j, i));
        if (len == 0) {
          SET_STRING_ELT(out, i, R_BlankString);
          continue;
        }
        const char* val = reinterpret_cast<const char*>(chunk->var_cell(j, i));
        SET_STRING_ELT(out, i, Rf_mkCharLenCE(val, len, CE_UTF8));
      }
      break;
    }
  case MY_RAW:
    {
      out = PROTECT(Rf_allocVector(VECSXP, n));
      for (R_xlen_t i = 0; i < n; ++i) {
        if (chunk->is_null(j, i)) {
          continue;
        }
        const size_t len = chunk->var_cell_length(j, i);
        SEXP bytes = Rf_allocVector(RAWSXP, static_cast<R_xlen_t>(len));
        SET_VECTOR_ELT(out, i, bytes);
        if (len > 0) {
          memcpy(RAW(bytes), chunk->var_cell(j, i), len);
        }
      }
      break;
    }
  default:
    return R_NilValue;
  }

  UNPROTECT(1);
  return out;
}

#ifdef RMARIADB_HAS_ALTREP

// ALTREP classes --------------------------------------------------------------
//
// data1 is an external pointer to a ColumnRef,
// which keeps the chunk alive for as long as the vector lives.
// data2 is R_NilValue until the vector is materialized,
// and then the plain vector that all methods read and write from then on.
// The chunk itself is never written to.

namespace {

struct ColumnRef {
  MariaChunkPtr chunk;
  int j;
};

R_altrep_class_t altint_class;
R_altrep_class_t altlgl_class;
R_altrep_class_t altreal_class;
R_altrep_class_t altstring_class;

}  // namespace

static void column_ref_finalize(SEXP ptr) {
  ColumnRef* ref = static_cast<ColumnRef*>(R_ExternalPtrAddr(ptr));
  R_ClearExternalPtr(ptr);
  delete ref;
}

static const ColumnRef* column_ref(SEXP x) {
  return static_cast<const ColumnRef*>(R_ExternalPtrAddr(R_altrep_data1(x)));
}

static SEXP materialized_or_null(SEXP x) {
  SEXP data2 = R_altrep_data2(x);
  return data2 == R_NilValue ? NULL : data2;
}

static SEXP materialize(SEXP x) {
  SEXP data2 = R_altrep_data2(x);
  if (data2 == R_NilValue) {
    const ColumnRef* ref = column_ref(x);
    data2 = PROTECT(chunk_column_materialize(ref->chunk.get(), ref->j));
    R_set_altrep_data2(x, data2);
    UNPROTECT(1);
  }
  return data2;
}

static void* plain_dataptr(SEXP data2) {
  switch (TYPEOF(data2)) {
  case INTSXP:
    return INTEGER(data2);
  case LGLSXP:
    return LOGICAL(data2);
  case REALSXP:
    return REAL(data2);
  case STRSXP:
    return const_cast<SEXP*>(STRING_PTR_RO(data2));
  default:
    Rf_error("Unexpected type of materialized column");
  }
}

// Common methods

static R_xlen_t column_length(SEXP x) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return XLENGTH(data2);
  }
  return static_cast<R_xlen_t>(column_ref(x)->chunk->n_rows());
}

static Rboolean column_inspect(
  SEXP x,
  int pre,
  int deep,
  int pvec,
  void (*inspect_subtree)(SEXP, int, int, int)
) {
  SEXP data2 = materialized_or_null(x);
  const ColumnRef* ref = column_ref(x);
  Rprintf(
    "RMariaDB column %d of %.0f rows (%s)\n",
    ref->j + 1,
    static_cast<double>(ref->chunk->n_rows()),
    data2 == NULL ? "not materialized" : "materialized"
  );
  if (data2 != NULL) {
    inspect_subtree(data2, pre, deep, pvec);
  }
  return TRUE;
}

// Returning NULL lets R serialize the values as a plain vector,
// so that readRDS() needs neither the chunk nor RMariaDB.
static SEXP column_serialized_state(SEXP /*x*/) {
  return NULL;
}

static void* column_dataptr(SEXP x, Rboolean /*writeable*/) {
  return plain_dataptr(materialize(x));
}

static const void* column_dataptr_or_null(SEXP x) {
  SEXP data2 = materialized_or_null(x);
  return data2 == NULL ? NULL : plain_dataptr(data2);
}

// Returning NULL makes R subset through Elt() or Get_region().
static SEXP column_extract_subset(SEXP /*x*/, SEXP /*indx*/, SEXP /*call*/) {
  return NULL;
}

// Element access, read from the chunk until materialized

static R_xlen_t region_size(SEXP x, R_xlen_t i, R_xlen_t n) {
  const R_xlen_t len = column_length(x);
  if (i >= len) {
    return 0;
  }
  return n < len - i ? n : len - i;
}

static int altint_elt(SEXP x, R_xlen_t i) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return INTEGER(data2)[i];
  }
  const ColumnRef* ref = column_ref(x);
  return ref->chunk->value_int(ref->j, i);
}

static R_xlen_t altint_get_region(SEXP x, R_xlen_t i, R_xlen_t n, int* buf) {
  const R_xlen_t ncopy = region_size(x, i, n);
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    memcpy(buf, INTEGER(data2) + i, ncopy * sizeof(int));
    return ncopy;
  }
  const ColumnRef* ref = column_ref(x);
  for (R_xlen_t k = 0; k < ncopy; ++k) {
    buf[k] = ref->chunk->value_int(ref->j, i + k);
  }
  return ncopy;
}

static int altlgl_elt(SEXP x, R_xlen_t i) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return LOGICAL(data2)[i];
  }
  const ColumnRef* ref = column_ref(x);
  return ref->chunk->value_bool(ref->j, i);
}

static R_xlen_t altlgl_get_region(SEXP x, R_xlen_t i, R_xlen_t n, int* buf) {
  const R_xlen_t ncopy = region_size(x, i, n);
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    memcpy(buf, LOGICAL(data2) + i, ncopy * sizeof(int));
    return ncopy;
  }
  const ColumnRef* ref = column_ref(x);
  for (R_xlen_t k = 0; k < ncopy; ++k) {
    buf[k] = ref->chunk->value_bool(ref->j, i + k);
  }
  return ncopy;
}

static double altreal_elt(SEXP x, R_xlen_t i) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return REAL(data2)[i];
  }
  const ColumnRef* ref = column_ref(x);
  return ref->chunk->value_real(ref->j, i);
}

static R_xlen_t altreal_get_region(
  SEXP x,
  R_xlen_t i,
  R_xlen_t n,
  double* buf
) {
  const R_xlen_t ncopy = region_size(x, i, n);
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    memcpy(buf, REAL(data2) + i, ncopy * sizeof(double));
    return ncopy;
  }
  const ColumnRef* ref = column_ref(x);
  for (R_xlen_t k = 0; k < ncopy; ++k) {
    buf[k] = ref->chunk->value_real(ref->j, i + k);
  }
  return ncopy;
}

static SEXP altstring_elt(SEXP x, R_xlen_t i) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return STRING_ELT(data2, i);
  }
  const ColumnRef* ref = column_ref(x);
  const MariaChunk* chunk = ref->chunk.get();
  if (chunk->is_null(ref->j, i)) {
    return NA_STRING;
  }
  const int len = static_cast<int>(chunk->var_cell_length(ref->j, i));
  if (len == 0) {
    return R_BlankString;
  }
  const char* val = reinterpret_cast<const char*>(chunk->var_cell(ref->j, i));
  return Rf_mkCharLenCE(val, len, CE_UTF8);
}

static void altstring_set_elt(SEXP x, R_xlen_t i, SEXP value) {
  SET_STRING_ELT(materialize(x), i, value);
}

static void set_common_methods(R_altrep_class_t cls) {
  R_set_altrep_Length_method(cls, column_length);
  R_set_altrep_Inspect_method(cls, column_inspect);
  R_set_altrep_Serialized_state_method(cls, column_serialized_state);
  R_set_altvec_Dataptr_method(cls, column_dataptr);
  R_set_altvec_Dataptr_or_null_method(cls, column_dataptr_or_null);
  R_set_altvec_Extract_subset_method(cls, column_extract_subset);
}

static void register_altrep_classes(DllInfo* dll) {
  altint_class = R_make_altinteger_class("mariadb_altint", "RMariaDB", dll);
  set_common_methods(altint_class);
  R_set_altinteger_Elt_method(altint_class, altint_elt);
  R_set_altinteger_Get_region_method(altint_class, altint_get_region);

  altlgl_class = R_make_altlogical_class("mariadb_altlgl", "RMariaDB", dll);
  set_common_methods(altlgl_class);
  R_set_altlogical_Elt_method(altlgl_class, altlgl_elt);
  R_set_altlogical_Get_region_method(altlgl_class, altlgl_get_region);

  altreal_class = R_make_altreal_class("mariadb_altreal", "RMariaDB", dll);
  set_common_methods(altreal_class);
  R_set_altreal_Elt_method(altreal_class, altreal_elt);
  R_set_altreal_Get_region_method(altreal_class, altreal_get_region);

  altstring_class =
    R_make_altstring_class("mariadb_altstring", "RMariaDB", dll);
  set_common_methods(altstring_class);
  R_set_altstring_Elt_method(altstring_class, altstring_elt);
  R_set_altstring_Set_elt_method(altstring_class, altstring_set_elt);
}

static const R_altrep_class_t* altrep_class_for(MariaFieldType type) {
  switch (type) {
  case MY_INT32:
    return &altint_class;
  case MY_LGL:
    return &altlgl_class;
  case MY_INT64:
  case MY_DBL:
  case MY_DATE:
  case MY_DATE_TIME:
  case MY_TIME:
    return &altreal_class;
  case MY_STR:
    return &altstring_class;
  case MY_RAW:
    // ALTLIST needs R >= 4.3
    return NULL;
  }
  return NULL;
}

#endif  // RMARIADB_HAS_ALTREP

[[cpp11::init]]
void init_altrep(DllInfo* dll) {
#ifdef RMARIADB_HAS_ALTREP
  register_altrep_classes(dll);
#else
  (void)dll;
#endif
}

// Data frame ------------------------------------------------------------------

// Called from C++ code, so every R API call that can fail goes through
// cpp11::safe, which turns the R error into a C++ exception.
static SEXP chunk_column(const MariaChunkPtr& chunk, int j) {
#ifdef RMARIADB_HAS_ALTREP
  const R_altrep_class_t* cls = altrep_class_for(chunk->type(j));
  if (cls != NULL) {
    cpp11::sexp ptr =
      cpp11::safe[R_MakeExternalPtr](nullptr, R_NilValue, R_NilValue);
    cpp11::safe[R_RegisterCFinalizerEx](ptr, column_ref_finalize, TRUE);
    ColumnRef* ref = new ColumnRef;
    ref->chunk = chunk;
    ref->j = j;
    R_SetExternalPtrAddr(ptr, ref);
    return cpp11::safe[R_new_altrep](*cls, ptr, R_NilValue);
  }
#endif
  return cpp11::safe[chunk_column_materialize](chunk.get(), j);
}

cpp11::list df_from_chunk(const MariaChunkPtr& chunk) {
  const int p = chunk->n_cols();

  std::vector<std::string> names;
  std::vector<MariaFieldType> types;
  for (int j = 0; j < p; ++j) {
    names.push_back(chunk->info(j).name);
    types.push_back(chunk->type(j));
  }

  cpp11::writable::list out =
    df_create_empty(names, static_cast<int>(chunk->n_rows()));
  for (int j = 0; j < p; ++j) {
    out[j] = chunk_column(chunk, j);
  }

  cpp11::list df(static_cast<SEXP>(out));
  df_s3(df, types);
  return df;
}

// Helpers for tests -----------------------------------------------------------

// The name of the RMariaDB ALTREP class of x, or "" for any other vector.
[[cpp11::register]]
std::string altrep_class_(SEXP x) {
#ifdef RMARIADB_HAS_ALTREP
  if (R_altrep_inherits(x, altint_class)) {
    return "mariadb_altint";
  }
  if (R_altrep_inherits(x, altlgl_class)) {
    return "mariadb_altlgl";
  }
  if (R_altrep_inherits(x, altreal_class)) {
    return "mariadb_altreal";
  }
  if (R_altrep_inherits(x, altstring_class)) {
    return "mariadb_altstring";
  }
#else
  (void)x;
#endif
  return "";
}

// Whether an RMariaDB ALTREP vector has been materialized.
[[cpp11::register]]
bool altrep_is_materialized_(SEXP x) {
  if (altrep_class_(x).empty()) {
    return false;
  }
#ifdef RMARIADB_HAS_ALTREP
  return R_altrep_data2(x) != R_NilValue;
#else
  return false;
#endif
}
