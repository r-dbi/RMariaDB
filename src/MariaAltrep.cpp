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

// The CHARSXP for cell (j, i) of the chunk.
// The chunk is not R memory, so its buffers do not move during allocation.
static SEXP chunk_string(const MariaChunk* chunk, int j, R_xlen_t i) {
  if (chunk->is_null(j, i)) {
    return NA_STRING;
  }
  const int len = static_cast<int>(chunk->var_cell_length(j, i));
  if (len == 0) {
    return R_BlankString;
  }
  const char* val = reinterpret_cast<const char*>(chunk->var_cell(j, i));
  return Rf_mkCharLenCE(val, len, CE_UTF8);
}

// Fills the elements of the character vector `out`
// that are still R_BlankString with the values of column j.
// Recomputing a value that is empty in the chunk is cheap and harmless.
static void chunk_strings_fill(const MariaChunk* chunk, int j, SEXP out) {
  const R_xlen_t n = XLENGTH(out);
  for (R_xlen_t i = 0; i < n; ++i) {
    if (STRING_ELT(out, i) == R_BlankString) {
      SET_STRING_ELT(out, i, chunk_string(chunk, j, i));
    }
  }
}

// Converts column j of the chunk to a plain R vector.
// Called from ALTREP methods, so it must not throw C++ exceptions.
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
      // Rf_allocVector() initializes all elements to R_BlankString
      out = PROTECT(Rf_allocVector(STRSXP, n));
      chunk_strings_fill(chunk, j, out);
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
// which keeps the chunk alive until the vector is materialized.
// Materializing stores the plain vector in data2
// and releases the reference to the chunk,
// so that a column that outlives its data frame
// does not keep the buffers of the other columns alive.
// From then on, all methods read and write data2.
// The chunk itself is never written to.
//
// Before that, data2 is R_NilValue,
// or for character vectors a cache of the elements returned by Elt(),
// because R expects STRING_ELT() to return a CHARSXP
// that stays reachable through the vector.
// Elements not yet expanded are R_BlankString in that cache.

namespace {

struct ColumnRef {
  MariaChunkPtr chunk;  // empty once materialized
  int j;
  R_xlen_t n;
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

static ColumnRef* column_ref(SEXP x) {
  return static_cast<ColumnRef*>(R_ExternalPtrAddr(R_altrep_data1(x)));
}

static bool is_materialized(SEXP x) {
  return !column_ref(x)->chunk;
}

static SEXP materialized_or_null(SEXP x) {
  return is_materialized(x) ? R_altrep_data2(x) : NULL;
}

static SEXP materialize(SEXP x) {
  ColumnRef* ref = column_ref(x);
  if (!ref->chunk) {
    return R_altrep_data2(x);
  }

  SEXP data2 = R_altrep_data2(x);
  if (data2 != R_NilValue) {
    // The cache of a character vector, complete it
    chunk_strings_fill(ref->chunk.get(), ref->j, data2);
  } else {
    data2 = PROTECT(chunk_column_materialize(ref->chunk.get(), ref->j));
    R_set_altrep_data2(x, data2);
    UNPROTECT(1);
  }
  ref->chunk.reset();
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
  return column_ref(x)->n;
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
    static_cast<double>(ref->n),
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

  SEXP cache = R_altrep_data2(x);
  if (cache == R_NilValue) {
    // Rf_allocVector() initializes all elements to R_BlankString
    cache = PROTECT(Rf_allocVector(STRSXP, column_length(x)));
    R_set_altrep_data2(x, cache);
    UNPROTECT(1);
  }
  SEXP elt = STRING_ELT(cache, i);
  if (elt != R_BlankString) {
    return elt;
  }

  const ColumnRef* ref = column_ref(x);
  elt = chunk_string(ref->chunk.get(), ref->j, i);
  if (elt != R_BlankString) {
    SET_STRING_ELT(cache, i, elt);
  }
  return elt;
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
    ref->n = static_cast<R_xlen_t>(chunk->n_rows());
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
  return is_materialized(x);
#else
  return false;
#endif
}

// Forces materialization by requesting the data pointer, as any consumer of the
// raw data would.
[[cpp11::register]]
void altrep_materialize_(SEXP x) {
  if (!altrep_class_(x).empty()) {
    (void)DATAPTR_RO(x);
  }
}

// The number of references to the chunk behind an RMariaDB ALTREP vector,
// 0 once it is materialized or for any other vector.
[[cpp11::register]]
int altrep_chunk_use_count_(SEXP x) {
  if (altrep_class_(x).empty()) {
    return 0;
  }
#ifdef RMARIADB_HAS_ALTREP
  return static_cast<int>(column_ref(x)->chunk.use_count());
#else
  return 0;
#endif
}
