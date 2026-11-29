#include "pch.h"

#include <R_ext/Altrep.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>

#include "MariaAltrep.h"
#include "MariaUtils.h"
#include "integer64.h"

// Conversion ------------------------------------------------------------------
//
// A column reads rows of the chunk,
// either all in order or those listed in an index (for subsets).
// A negative row stands for an element that is NA.

// The CHARSXP for cell (j, row) of the chunk.
// The chunk is not R memory, so its buffers do not move during allocation.
static SEXP chunk_string(const MariaChunk* chunk, int j, R_xlen_t row) {
  if (row < 0 || chunk->is_null(j, row)) {
    return NA_STRING;
  }
  switch (chunk->type(j)) {
  case MY_INT64:
  case MY_UINT64:
    return Rf_mkCharCE(chunk->value_decimal(j, row).c_str(), CE_UTF8);
  default:
    break;
  }
  const int len = static_cast<int>(chunk->var_cell_length(j, row));
  if (len == 0) {
    return R_BlankString;
  }
  const char* val = reinterpret_cast<const char*>(chunk->var_cell(j, row));
  return Rf_mkCharLenCE(val, len, CE_UTF8);
}

static int chunk_int(const MariaChunk* chunk, int j, R_xlen_t row) {
  return row < 0 ? NA_INTEGER : chunk->value_int(j, row);
}

static int chunk_bool(const MariaChunk* chunk, int j, R_xlen_t row) {
  return row < 0 ? NA_LOGICAL : chunk->value_bool(j, row);
}

static double chunk_real(const MariaChunk* chunk, int j, R_xlen_t row) {
  return row < 0 ? NA_REAL : chunk->value_real(j, row);
}

// The rows of the chunk that a column reads
struct ColumnRows {
  const R_xlen_t* index;  // NULL for rows 0, ..., n - 1
  R_xlen_t n;

  R_xlen_t operator[](R_xlen_t i) const {
    return index == NULL ? i : index[i];
  }
};

// Fills the elements of the character vector `out`
// that are still R_BlankString with the values of column j.
// Recomputing a value that is empty in the chunk is cheap and harmless.
static void chunk_strings_fill(
  const MariaChunk* chunk,
  int j,
  ColumnRows rows,
  SEXP out
) {
  for (R_xlen_t i = 0; i < rows.n; ++i) {
    if (STRING_ELT(out, i) == R_BlankString) {
      SET_STRING_ELT(out, i, chunk_string(chunk, j, rows[i]));
    }
  }
}

// Converts column j of the chunk to a plain R vector of type `type`,
// or to integer64 for a signed 64-bit integer column if `integer64` is set.
// Called from ALTREP methods, so it must not throw C++ exceptions.
static SEXP chunk_column_materialize(
  const MariaChunk* chunk,
  int j,
  ColumnRows rows,
  SEXPTYPE type,
  bool integer64
) {
  const R_xlen_t n = rows.n;
  SEXP out = R_NilValue;

  if (chunk->type(j) == MY_RAW) {
    out = PROTECT(Rf_allocVector(VECSXP, n));
    for (R_xlen_t i = 0; i < n; ++i) {
      const R_xlen_t row = rows[i];
      if (row < 0 || chunk->is_null(j, row)) {
        continue;
      }
      const size_t len = chunk->var_cell_length(j, row);
      SEXP bytes = Rf_allocVector(RAWSXP, static_cast<R_xlen_t>(len));
      SET_VECTOR_ELT(out, i, bytes);
      if (len > 0) {
        memcpy(RAW(bytes), chunk->var_cell(j, row), len);
      }
    }
    UNPROTECT(1);
    return out;
  }

  switch (type) {
  case INTSXP:
    {
      out = PROTECT(Rf_allocVector(INTSXP, n));
      int* p = INTEGER(out);
      for (R_xlen_t i = 0; i < n; ++i) {
        p[i] = chunk_int(chunk, j, rows[i]);
      }
      break;
    }
  case LGLSXP:
    {
      out = PROTECT(Rf_allocVector(LGLSXP, n));
      int* p = LOGICAL(out);
      for (R_xlen_t i = 0; i < n; ++i) {
        p[i] = chunk_bool(chunk, j, rows[i]);
      }
      break;
    }
  case REALSXP:
    {
      out = PROTECT(Rf_allocVector(REALSXP, n));
      double* p = REAL(out);
      for (R_xlen_t i = 0; i < n; ++i) {
        const R_xlen_t row = rows[i];
        if (integer64 && row < 0) {
          const int64_t na = NA_INTEGER64;
          memcpy(&p[i], &na, sizeof(na));
        } else if (integer64) {
          p[i] = chunk->value_integer64(j, row);
        } else {
          p[i] = chunk_real(chunk, j, row);
        }
      }
      break;
    }
  case STRSXP:
    {
      // Rf_allocVector() initializes all elements to R_BlankString
      out = PROTECT(Rf_allocVector(STRSXP, n));
      chunk_strings_fill(chunk, j, rows, out);
      break;
    }
  default:
    return R_NilValue;
  }

  UNPROTECT(1);
  return out;
}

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
// Columns of a class whose methods read exact values from the storage
// (mariadb_uint64) keep the reference after materializing,
// until a writable data pointer is requested,
// because a write would make the stored values stale.
// Subsets and duplicates of such columns read the same chunk,
// through an index of rows.
//
// Before that, data2 is R_NilValue,
// or for character vectors a cache of the elements returned by Elt(),
// because R expects STRING_ELT() to return a CHARSXP
// that stays reachable through the vector.
// Elements not yet expanded are R_BlankString in that cache.

namespace {

struct ColumnRef {
  MariaChunkPtr chunk;  // empty once detached from the storage
  int j;
  R_xlen_t n;
  bool materialized;
  bool keep_storage;
  // The chunk row of each element, -1 for NA; empty for rows 0, ..., n - 1
  std::vector<R_xlen_t> index;

  ColumnRef() : j(0), n(0), materialized(false), keep_storage(false) {}

  ColumnRows rows() const {
    ColumnRows out;
    out.index = index.empty() ? NULL : index.data();
    out.n = n;
    return out;
  }

  R_xlen_t row(R_xlen_t i) const {
    return index.empty() ? i : index[i];
  }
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

static const R_altrep_class_t* altrep_class_for(SEXPTYPE type) {
  switch (type) {
  case INTSXP:
    return &altint_class;
  case LGLSXP:
    return &altlgl_class;
  case REALSXP:
    return &altreal_class;
  case STRSXP:
    return &altstring_class;
  default:
    // ALTLIST needs R >= 4.3
    return NULL;
  }
}

// A new column of type `type` that reads column j of the chunk.
// Its index has `n_index` rows, to be filled in by the caller.
// Uses only the R API, so it can be called from ALTREP methods;
// C++ code calls it through cpp11::safe.
static SEXP new_column(
  SEXPTYPE type,
  const MariaChunkPtr* chunk,
  int j,
  R_xlen_t n,
  bool keep_storage,
  R_xlen_t n_index
) {
  SEXP ptr = PROTECT(R_MakeExternalPtr(NULL, R_NilValue, R_NilValue));
  R_RegisterCFinalizerEx(ptr, column_ref_finalize, TRUE);

  ColumnRef* ref = NULL;
  try {
    ref = new ColumnRef;
    R_SetExternalPtrAddr(ptr, ref);
    ref->index.resize(n_index);
  } catch (...) {
    ref = NULL;
  }
  if (ref == NULL || static_cast<R_xlen_t>(ref->index.size()) != n_index) {
    Rf_error("Cannot allocate the column");
  }
  ref->chunk = *chunk;
  ref->j = j;
  ref->n = n;
  ref->keep_storage = keep_storage;

  SEXP out = R_new_altrep(*altrep_class_for(type), ptr, R_NilValue);
  UNPROTECT(1);
  return out;
}

static bool is_materialized(SEXP x) {
  return column_ref(x)->materialized;
}

static SEXP materialized_or_null(SEXP x) {
  return is_materialized(x) ? R_altrep_data2(x) : NULL;
}

static SEXP materialize(SEXP x, bool writeable) {
  ColumnRef* ref = column_ref(x);
  SEXP data2 = R_altrep_data2(x);

  if (!ref->materialized) {
    if (data2 != R_NilValue) {
      // The cache of a character vector, complete it
      chunk_strings_fill(ref->chunk.get(), ref->j, ref->rows(), data2);
    } else {
      data2 = PROTECT(chunk_column_materialize(
        ref->chunk.get(),
        ref->j,
        ref->rows(),
        TYPEOF(x),
        false
      ));
      R_set_altrep_data2(x, data2);
      UNPROTECT(1);
    }
    ref->materialized = true;
  }

  if (ref->chunk && (writeable || !ref->keep_storage)) {
    ref->chunk.reset();
    std::vector<R_xlen_t>().swap(ref->index);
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
    "RMariaDB column %d of %.0f rows (%s%s)\n",
    ref->j + 1,
    static_cast<double>(ref->n),
    data2 == NULL ? "not materialized" : "materialized",
    ref->chunk && data2 != NULL ? ", storage kept" : ""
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

static void* column_dataptr(SEXP x, Rboolean writeable) {
  return plain_dataptr(materialize(x, writeable != FALSE));
}

static const void* column_dataptr_or_null(SEXP x) {
  SEXP data2 = materialized_or_null(x);
  return data2 == NULL ? NULL : plain_dataptr(data2);
}

// Columns that keep their storage are subset and duplicated
// into new columns that read the same chunk.
// For all other columns, returning NULL makes R subset through Elt()
// or Get_region(), and duplicate into a plain vector.
static SEXP column_extract_subset(SEXP x, SEXP indx, SEXP /*call*/) {
  const ColumnRef* ref = column_ref(x);
  if (!ref->keep_storage || !ref->chunk) {
    return NULL;
  }
  if (TYPEOF(indx) != INTSXP && TYPEOF(indx) != REALSXP) {
    return NULL;
  }

  const R_xlen_t n = XLENGTH(indx);
  SEXP out =
    PROTECT(new_column(TYPEOF(x), &ref->chunk, ref->j, n, ref->keep_storage, n)
    );
  ColumnRef* out_ref = column_ref(out);
  for (R_xlen_t k = 0; k < n; ++k) {
    // One-based, NA and indexes beyond the end give NA
    R_xlen_t i = -1;
    if (TYPEOF(indx) == INTSXP) {
      const int v = INTEGER_ELT(indx, k);
      if (v != NA_INTEGER) {
        i = static_cast<R_xlen_t>(v) - 1;
      }
    } else {
      const double v = REAL_ELT(indx, k);
      if (!ISNAN(v)) {
        i = static_cast<R_xlen_t>(v) - 1;
      }
    }
    out_ref->index[k] = i >= 0 && i < ref->n ? ref->row(i) : -1;
  }
  UNPROTECT(1);
  return out;
}

static SEXP column_duplicate(SEXP x, Rboolean /*deep*/) {
  const ColumnRef* ref = column_ref(x);
  if (!ref->keep_storage || !ref->chunk) {
    return NULL;
  }
  const R_xlen_t n_index = static_cast<R_xlen_t>(ref->index.size());
  SEXP out = PROTECT(new_column(
    TYPEOF(x),
    &ref->chunk,
    ref->j,
    ref->n,
    ref->keep_storage,
    n_index
  ));
  ColumnRef* out_ref = column_ref(out);
  std::copy(ref->index.begin(), ref->index.end(), out_ref->index.begin());
  UNPROTECT(1);
  return out;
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
  return chunk_int(ref->chunk.get(), ref->j, ref->row(i));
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
    buf[k] = chunk_int(ref->chunk.get(), ref->j, ref->row(i + k));
  }
  return ncopy;
}

static int altlgl_elt(SEXP x, R_xlen_t i) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return LOGICAL(data2)[i];
  }
  const ColumnRef* ref = column_ref(x);
  return chunk_bool(ref->chunk.get(), ref->j, ref->row(i));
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
    buf[k] = chunk_bool(ref->chunk.get(), ref->j, ref->row(i + k));
  }
  return ncopy;
}

static double altreal_elt(SEXP x, R_xlen_t i) {
  SEXP data2 = materialized_or_null(x);
  if (data2 != NULL) {
    return REAL(data2)[i];
  }
  const ColumnRef* ref = column_ref(x);
  return chunk_real(ref->chunk.get(), ref->j, ref->row(i));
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
    buf[k] = chunk_real(ref->chunk.get(), ref->j, ref->row(i + k));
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
  elt = chunk_string(ref->chunk.get(), ref->j, ref->row(i));
  if (elt != R_BlankString) {
    SET_STRING_ELT(cache, i, elt);
  }
  return elt;
}

static void altstring_set_elt(SEXP x, R_xlen_t i, SEXP value) {
  SET_STRING_ELT(materialize(x, true), i, value);
}

static void set_common_methods(R_altrep_class_t cls) {
  R_set_altrep_Length_method(cls, column_length);
  R_set_altrep_Inspect_method(cls, column_inspect);
  R_set_altrep_Serialized_state_method(cls, column_serialized_state);
  R_set_altrep_Duplicate_method(cls, column_duplicate);
  R_set_altvec_Dataptr_method(cls, column_dataptr);
  R_set_altvec_Dataptr_or_null_method(cls, column_dataptr_or_null);
  R_set_altvec_Extract_subset_method(cls, column_extract_subset);
}

// The method tables point into this shared library.
// Columns still alive when it is unloaded (pkgload::load_all(),
// devtools::unload()) crash R on their next access, as with other ALTREP
// packages.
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

[[cpp11::init]]
void init_altrep(DllInfo* dll) {
  register_altrep_classes(dll);
}

// Data frame ------------------------------------------------------------------

// Called from C++ code, so every R API call that can fail goes through
// cpp11::safe, which turns the R error into a C++ exception.
//
// Columns of signed 64-bit integers are built eagerly as integer64,
// and with any other `bigint` they convert from the stored values on access.
static SEXP chunk_column(
  const MariaChunkPtr& chunk,
  int j,
  MariaBigint bigint
) {
  const MariaFieldType type = chunk->type(j);
  const SEXPTYPE sexptype = type_sexp(type, bigint);
  const R_xlen_t n = static_cast<R_xlen_t>(chunk->n_rows());

  if (type == MY_RAW || type_is_integer64(type, bigint)) {
    ColumnRows rows;
    rows.index = NULL;
    rows.n = n;
    return cpp11::safe[chunk_column_materialize](
      chunk.get(),
      j,
      rows,
      sexptype,
      type_is_integer64(type, bigint)
    );
  }

  const bool keep_storage = type == MY_UINT64 && bigint == BIGINT_INTEGER64;
  return cpp11::safe[new_column](
    sexptype,
    &chunk,
    j,
    n,
    keep_storage,
    static_cast<R_xlen_t>(0)
  );
}

cpp11::list df_from_chunk(const MariaChunkPtr& chunk, MariaBigint bigint) {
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
    out[j] = chunk_column(chunk, j, bigint);
  }

  cpp11::list df(static_cast<SEXP>(out));
  df_s3(df, types, bigint);
  return df;
}

// Exact values of mariadb_uint64 ----------------------------------------------

// The reference of a BIGINT UNSIGNED column that still reads its storage,
// or NULL.
static const ColumnRef* uint64_storage(SEXP x) {
  if (!ALTREP(x) || !R_altrep_inherits(x, altreal_class)) {
    return NULL;
  }
  const ColumnRef* ref = column_ref(x);
  if (!ref->chunk || ref->chunk->type(ref->j) != MY_UINT64) {
    return NULL;
  }
  return ref;
}

// Exact decimal text of a mariadb_uint64 column, NA for NULL,
// or NULL if the column does not read its storage (anymore).
[[cpp11::register]]
SEXP uint64_to_character_(SEXP x) {
  const ColumnRef* ref = uint64_storage(x);
  if (ref == NULL) {
    return R_NilValue;
  }
  cpp11::writable::strings out(static_cast<R_xlen_t>(ref->n));
  for (R_xlen_t i = 0; i < ref->n; ++i) {
    out[i] = cpp11::safe[chunk_string](ref->chunk.get(), ref->j, ref->row(i));
  }
  return out;
}

// The values of a mariadb_uint64 column as integer64,
// NA for NULL and for values that do not fit, with the number of the latter,
// or NULL if the column does not read its storage (anymore).
[[cpp11::register]]
SEXP uint64_to_integer64_(SEXP x) {
  using namespace cpp11::literals;
  const ColumnRef* ref = uint64_storage(x);
  if (ref == NULL) {
    return R_NilValue;
  }
  const MariaChunk* chunk = ref->chunk.get();
  cpp11::writable::doubles out(static_cast<R_xlen_t>(ref->n));
  double* p = REAL(out);
  int n_overflow = 0;
  for (R_xlen_t i = 0; i < ref->n; ++i) {
    const R_xlen_t row = ref->row(i);
    int64_t value = NA_INTEGER64;
    if (row >= 0 && !chunk->is_null(ref->j, row)) {
      const uint64_t u = chunk->value_uint64(ref->j, row);
      if (u > static_cast<uint64_t>(INT64_MAX)) {
        ++n_overflow;
      } else {
        value = static_cast<int64_t>(u);
      }
    }
    memcpy(&p[i], &value, sizeof(value));
  }
  return cpp11::writable::list({ "value"_nm = out,
                                 "n_overflow"_nm = n_overflow });
}

// Helpers for tests -----------------------------------------------------------

// The name of the RMariaDB ALTREP class of x, or "" for any other vector.
[[cpp11::register]]
std::string altrep_class_(SEXP x) {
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
  return "";
}

// Whether an RMariaDB ALTREP vector has been materialized.
[[cpp11::register]]
bool altrep_is_materialized_(SEXP x) {
  if (altrep_class_(x).empty()) {
    return false;
  }
  return is_materialized(x);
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
  return static_cast<int>(column_ref(x)->chunk.use_count());
}
