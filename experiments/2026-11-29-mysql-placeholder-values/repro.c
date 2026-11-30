/*
 * Plain-C reproducer for r-dbi/RMariaDB#638:
 * the value of a `?` placeholder column, such as `SELECT ? AS x` with a DOUBLE parameter,
 * comes back as "" on MySQL 8.4 with libmysqlclient.
 *
 * Builds against libmariadb (Connector/C) and libmysqlclient alike.
 * Connects through the Unix socket in $EXP_SOCKET as $EXP_USER (default: $USER)
 * with an empty password, as set up by ankane/setup-mysql and ankane/setup-mariadb.
 * $EXP_PLUGIN_DIR, if set, is passed as MYSQL_PLUGIN_DIR.
 *
 * Variants:
 *   a  the approach of RMariaDB's src/MariaRow.cpp:
 *      bind a string with an empty buffer, fetch, refetch at the reported length
 *   b  prepare-time vs post-execute metadata of `?`, `? + 1`, `IF(?, ?, ?)`
 *   c1 a 256-byte string buffer, refetch for longer values
 *   c2 bind the result after each execute with the post-execute type
 *   c3 STMT_ATTR_UPDATE_MAX_LENGTH + mysql_stmt_store_result, buffer of max_length
 *   c4 empty buffer as in a, but refetch with a buffer of at least 64 bytes
 *   c5 c2, and re-prepare the statement when a non-NULL parameter changes its type
 *
 * Every variant prints one line starting with "VERDICT ".
 */

#include <mysql.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef MARIADB_PACKAGE_VERSION
typedef my_bool flag_t;
#define CLIENT_FLAVOR "libmariadb"
#else
typedef bool flag_t;
#define CLIENT_FLAVOR "libmysqlclient"
#endif

/* ---- values ---------------------------------------------------------- */

enum kind { K_NULL, K_DOUBLE, K_INT, K_DATE, K_STRING, K_BLOB };

typedef struct {
  enum kind kind;
  double d;
  long long i;
  const char* s; /* K_STRING, K_BLOB */
  unsigned long len;
} val_t;

static char str300[301];
static const unsigned char blob2[2] = {0x00, 0xff};

static val_t v_null(void) { val_t v = {K_NULL, 0, 0, NULL, 0}; return v; }
static val_t v_dbl(double d) { val_t v = {K_DOUBLE, d, 0, NULL, 0}; return v; }
static val_t v_int(long long i) { val_t v = {K_INT, 0, i, NULL, 0}; return v; }
static val_t v_date(void) { val_t v = {K_DATE, 0, 0, NULL, 0}; return v; }
static val_t v_str(const char* s) { val_t v = {K_STRING, 0, 0, s, strlen(s)}; return v; }
static val_t v_blob(void) { val_t v = {K_BLOB, 0, 0, (const char*)blob2, 2}; return v; }

static const char* val_label(const val_t* v) {
  static char buf[64];
  switch (v->kind) {
  case K_NULL: return "NULL";
  case K_DOUBLE: snprintf(buf, sizeof buf, "%.17g", v->d); return buf;
  case K_INT: snprintf(buf, sizeof buf, "%lld", v->i); return buf;
  case K_DATE: return "DATE'2024-01-02'";
  case K_STRING:
    if (v->len > 20) { snprintf(buf, sizeof buf, "str%lu", v->len); return buf; }
    snprintf(buf, sizeof buf, "'%s'", v->s); return buf;
  case K_BLOB: return "blob(00ff)";
  }
  return "?";
}

/* Does the fetched text (or bytes) represent the expected value? */
static bool matches(const val_t* want, bool is_null, const char* got, unsigned long len) {
  char tmp[512];
  if (want->kind == K_NULL) return is_null;
  if (is_null) return false;
  if (len >= sizeof tmp && want->kind != K_STRING && want->kind != K_BLOB) return false;
  switch (want->kind) {
  case K_DOUBLE: {
    if (len == 0) return false;
    memcpy(tmp, got, len); tmp[len] = 0;
    char* end; double d = strtod(tmp, &end);
    return *end == 0 && d == want->d;
  }
  case K_INT: {
    if (len == 0) return false;
    memcpy(tmp, got, len); tmp[len] = 0;
    char* end; long long i = strtoll(tmp, &end, 10);
    /* accept "42" and also "42.0"-free forms only */
    return *end == 0 && i == want->i;
  }
  case K_DATE:
    return (len == 10 || len == 19) && memcmp(got, "2024-01-02", 10) == 0 &&
           (len == 10 || memcmp(got + 10, " 00:00:00", 9) == 0);
  case K_STRING:
  case K_BLOB:
    return len == want->len && memcmp(got, want->s, len) == 0;
  default:
    return false;
  }
}

static const char* shown(bool is_null, const char* got, unsigned long len) {
  /* Up to 24 bytes at 4 characters each as \xNN, two quotes and the terminator. */
  static char buf[24 * 4 + 3];
  if (is_null) return "NULL";
  if (len > 24) { snprintf(buf, sizeof buf, "<%lu bytes>", len); return buf; }
  size_t o = 0;
  buf[o++] = '\'';
  for (unsigned long k = 0; k < len; k++) {
    unsigned char c = (unsigned char)got[k];
    if (c >= 32 && c < 127) buf[o++] = (char)c;
    else o += (size_t)snprintf(buf + o, sizeof buf - o, "\\x%02x", c);
  }
  buf[o++] = '\'';
  buf[o] = 0;
  return buf;
}

static const char* type_name(enum enum_field_types t) {
  static char buf[16];
  switch (t) {
  case MYSQL_TYPE_DECIMAL: return "DECIMAL";
  case MYSQL_TYPE_TINY: return "TINY";
  case MYSQL_TYPE_SHORT: return "SHORT";
  case MYSQL_TYPE_LONG: return "LONG";
  case MYSQL_TYPE_FLOAT: return "FLOAT";
  case MYSQL_TYPE_DOUBLE: return "DOUBLE";
  case MYSQL_TYPE_NULL: return "NULL";
  case MYSQL_TYPE_TIMESTAMP: return "TIMESTAMP";
  case MYSQL_TYPE_LONGLONG: return "LONGLONG";
  case MYSQL_TYPE_INT24: return "INT24";
  case MYSQL_TYPE_DATE: return "DATE";
  case MYSQL_TYPE_TIME: return "TIME";
  case MYSQL_TYPE_DATETIME: return "DATETIME";
  case MYSQL_TYPE_YEAR: return "YEAR";
  case MYSQL_TYPE_VARCHAR: return "VARCHAR";
  case MYSQL_TYPE_BIT: return "BIT";
  case MYSQL_TYPE_NEWDECIMAL: return "NEWDECIMAL";
  case MYSQL_TYPE_BLOB: return "BLOB";
  case MYSQL_TYPE_MEDIUM_BLOB: return "MEDIUM_BLOB";
  case MYSQL_TYPE_LONG_BLOB: return "LONG_BLOB";
  case MYSQL_TYPE_TINY_BLOB: return "TINY_BLOB";
  case MYSQL_TYPE_VAR_STRING: return "VAR_STRING";
  case MYSQL_TYPE_STRING: return "STRING";
  default: snprintf(buf, sizeof buf, "type%d", (int)t); return buf;
  }
}

/* ---- connection and statements ---------------------------------------- */

static MYSQL* conn;

static void die(const char* what, const char* err) {
  printf("FATAL %s: %s\n", what, err);
  printf("VERDICT setup: ERROR (%s: %s)\n", what, err);
  exit(1);
}

static MYSQL_STMT* prepare(const char* sql) {
  MYSQL_STMT* st = mysql_stmt_init(conn);
  if (!st) die("mysql_stmt_init", mysql_error(conn));
  if (mysql_stmt_prepare(st, sql, (unsigned long)strlen(sql)) != 0) die(sql, mysql_stmt_error(st));
  return st;
}

/* Parameter buffers live here so that they outlive mysql_stmt_bind_param(). */
#define MAXP 3
static MYSQL_BIND pbind[MAXP];
static flag_t pnull[MAXP];
static unsigned long plen[MAXP];
static MYSQL_TIME pdate;

static int bind_params(MYSQL_STMT* st, const val_t* vals, int n) {
  memset(pbind, 0, sizeof pbind);
  for (int k = 0; k < n; k++) {
    const val_t* v = &vals[k];
    pnull[k] = v->kind == K_NULL;
    pbind[k].is_null = &pnull[k];
    switch (v->kind) {
    case K_NULL:
      pbind[k].buffer_type = MYSQL_TYPE_NULL;
      break;
    case K_DOUBLE:
      pbind[k].buffer_type = MYSQL_TYPE_DOUBLE;
      pbind[k].buffer = (void*)&v->d;
      break;
    case K_INT:
      pbind[k].buffer_type = MYSQL_TYPE_LONGLONG;
      pbind[k].buffer = (void*)&v->i;
      break;
    case K_DATE:
      memset(&pdate, 0, sizeof pdate);
      pdate.year = 2024; pdate.month = 1; pdate.day = 2;
      pdate.time_type = MYSQL_TIMESTAMP_DATE;
      pbind[k].buffer_type = MYSQL_TYPE_DATE;
      pbind[k].buffer = &pdate;
      pbind[k].buffer_length = sizeof pdate;
      break;
    case K_STRING:
    case K_BLOB:
      pbind[k].buffer_type = v->kind == K_STRING ? MYSQL_TYPE_STRING : MYSQL_TYPE_BLOB;
      pbind[k].buffer = (void*)v->s;
      pbind[k].buffer_length = v->len;
      plen[k] = v->len;
      pbind[k].length = &plen[k];
      break;
    }
  }
  return mysql_stmt_bind_param(st, pbind) != 0;
}

static void drain(MYSQL_STMT* st) {
  while (mysql_stmt_fetch(st) == 0) {}
  mysql_stmt_free_result(st);
}

/* ---- fetch strategies -------------------------------------------------- */

/* Result of one execution. */
typedef struct {
  bool ok;              /* no API error */
  bool is_null;
  char* val;            /* malloc'd */
  unsigned long len;
  char note[200];
} res_t;

/* State shared over the executions of one prepared statement. */
typedef struct {
  MYSQL_BIND rb;
  unsigned long rlen;
  flag_t rnull, rerr;
  char* buf;
  unsigned long buflen;
} st_state;

static void bind_string(MYSQL_STMT* st, st_state* s, enum enum_field_types type, unsigned long buflen) {
  memset(&s->rb, 0, sizeof s->rb);
  free(s->buf);
  s->buf = buflen ? calloc(1, buflen) : NULL;
  s->buflen = buflen;
  s->rb.buffer_type = type;
  s->rb.buffer = s->buf;
  s->rb.buffer_length = buflen;
  s->rb.length = &s->rlen;
  s->rb.is_null = &s->rnull;
  s->rb.error = &s->rerr;
  if (mysql_stmt_bind_result(st, &s->rb) != 0) die("mysql_stmt_bind_result", mysql_stmt_error(st));
}

/* Refetch column 0 into a fresh buffer of `size` bytes; the reported length lands in *len. */
static int refetch(MYSQL_STMT* st, enum enum_field_types type, unsigned long size, char** out, unsigned long* len) {
  MYSQL_BIND b;
  flag_t isnull = 0, err = 0;
  memset(&b, 0, sizeof b);
  *out = calloc(1, size + 1);
  b.buffer_type = type;
  b.buffer = *out;
  b.buffer_length = size;
  b.length = len;
  b.is_null = &isnull;
  b.error = &err;
  int rc = mysql_stmt_fetch_column(st, &b, 0, 0);
  if (*len > size) *len = size;
  return rc;
}

static void post_types(MYSQL_STMT* st, char* out, size_t n) {
  MYSQL_RES* md = mysql_stmt_result_metadata(st);
  if (!md) { snprintf(out, n, "nometa"); return; }
  MYSQL_FIELD* f = mysql_fetch_field_direct(md, 0);
  snprintf(out, n, "%s/cs%u/len%lu", type_name(f->type), f->charsetnr, f->length);
  mysql_free_result(md);
}

/* a: RMariaDB on main.  Bind once before the first execute, empty string buffer. */
static res_t run_empty(MYSQL_STMT* st, st_state* s, int set, unsigned long buflen, unsigned long minref) {
  res_t r = {true, false, NULL, 0, ""};
  if (set == 0) bind_string(st, s, MYSQL_TYPE_STRING, buflen);
  if (mysql_stmt_execute(st) != 0) {
    r.ok = false; snprintf(r.note, sizeof r.note, "execute: %s", mysql_stmt_error(st)); return r;
  }
  char pt[64]; post_types(st, pt, sizeof pt);
  int rc = mysql_stmt_fetch(st);
  if (rc == 1 || rc == MYSQL_NO_DATA) {
    r.ok = false; snprintf(r.note, sizeof r.note, "fetch rc=%d: %s", rc, mysql_stmt_error(st)); return r;
  }
  unsigned long reported = s->rlen;
  r.is_null = s->rnull;
  if (!r.is_null) {
    unsigned long want = reported;
    if (want < minref) want = minref;
    if (want > s->buflen) {
      if (refetch(st, MYSQL_TYPE_STRING, want, &r.val, &r.len) != 0) {
        r.ok = false; snprintf(r.note, sizeof r.note, "fetch_column: %s", mysql_stmt_error(st));
      }
    } else {
      r.len = reported;
      r.val = malloc(reported + 1);
      if (reported > 0) memcpy(r.val, s->buf, reported);
    }
  }
  snprintf(r.note + strlen(r.note), sizeof r.note - strlen(r.note),
           "rc=%s reported_len=%lu error=%d post=%s",
           rc == MYSQL_DATA_TRUNCATED ? "TRUNCATED" : "0", reported, (int)s->rerr, pt);
  drain(st);
  return r;
}

static res_t run_a(MYSQL_STMT* st, st_state* s, int set) { return run_empty(st, s, set, 0, 0); }
static res_t run_c1(MYSQL_STMT* st, st_state* s, int set) { return run_empty(st, s, set, 256, 0); }
static res_t run_c4(MYSQL_STMT* st, st_state* s, int set) { return run_empty(st, s, set, 0, 64); }

/* c2: rebind after every execute with the post-execute type. */
static res_t run_c2(MYSQL_STMT* st, st_state* s, int set) {
  res_t r = {true, false, NULL, 0, ""};
  (void)set;
  if (mysql_stmt_execute(st) != 0) {
    r.ok = false; snprintf(r.note, sizeof r.note, "execute: %s", mysql_stmt_error(st)); return r;
  }
  MYSQL_RES* md = mysql_stmt_result_metadata(st);
  if (!md) {
    r.ok = false; snprintf(r.note, sizeof r.note, "result_metadata: %s", mysql_stmt_error(st)); return r;
  }
  MYSQL_FIELD* f = mysql_fetch_field_direct(md, 0);
  enum enum_field_types t = f->type;
  unsigned int cs = f->charsetnr;
  mysql_free_result(md);

  enum { AS_DOUBLE, AS_INT, AS_TIME, AS_TEXT } how;
  enum enum_field_types bt;
  unsigned long size;
  switch (t) {
  case MYSQL_TYPE_FLOAT: case MYSQL_TYPE_DOUBLE:
    how = AS_DOUBLE; bt = MYSQL_TYPE_DOUBLE; size = sizeof(double); break;
  case MYSQL_TYPE_TINY: case MYSQL_TYPE_SHORT: case MYSQL_TYPE_LONG:
  case MYSQL_TYPE_INT24: case MYSQL_TYPE_LONGLONG: case MYSQL_TYPE_YEAR:
    how = AS_INT; bt = MYSQL_TYPE_LONGLONG; size = sizeof(long long); break;
  case MYSQL_TYPE_DATE: case MYSQL_TYPE_DATETIME: case MYSQL_TYPE_TIMESTAMP: case MYSQL_TYPE_TIME:
    how = AS_TIME; bt = t; size = sizeof(MYSQL_TIME); break;
  default: /* strings, blobs, decimals, NULL: empty buffer + fetch_column, as on main */
    how = AS_TEXT; bt = cs == 63 ? MYSQL_TYPE_BLOB : MYSQL_TYPE_STRING; size = 0; break;
  }
  bind_string(st, s, bt, size);
  int rc = mysql_stmt_fetch(st);
  if (rc == 1 || rc == MYSQL_NO_DATA) {
    r.ok = false; snprintf(r.note, sizeof r.note, "fetch rc=%d: %s", rc, mysql_stmt_error(st)); return r;
  }
  r.is_null = s->rnull;
  if (!r.is_null) {
    char tmp[64];
    switch (how) {
    case AS_DOUBLE: snprintf(tmp, sizeof tmp, "%.17g", *(double*)s->buf); break;
    case AS_INT: snprintf(tmp, sizeof tmp, "%lld", *(long long*)s->buf); break;
    case AS_TIME: {
      MYSQL_TIME* tm = (MYSQL_TIME*)s->buf;
      if (t == MYSQL_TYPE_DATE) snprintf(tmp, sizeof tmp, "%04u-%02u-%02u", tm->year, tm->month, tm->day);
      else snprintf(tmp, sizeof tmp, "%04u-%02u-%02u %02u:%02u:%02u", tm->year, tm->month, tm->day, tm->hour, tm->minute, tm->second);
      break;
    }
    case AS_TEXT: tmp[0] = 0; break;
    }
    if (how == AS_TEXT) {
      if (s->rlen > 0 && refetch(st, bt, s->rlen, &r.val, &r.len) != 0) {
        r.ok = false; snprintf(r.note, sizeof r.note, "fetch_column: %s", mysql_stmt_error(st));
      }
      if (!r.val) { r.val = calloc(1, 1); r.len = 0; }
    } else {
      r.len = strlen(tmp);
      r.val = strdup(tmp);
    }
  }
  snprintf(r.note + strlen(r.note), sizeof r.note - strlen(r.note),
           "post=%s/cs%u bound_as=%s", type_name(t), cs, type_name(bt));
  drain(st);
  return r;
}

/* c3: STMT_ATTR_UPDATE_MAX_LENGTH + store_result, then a buffer of max_length. */
static res_t run_c3(MYSQL_STMT* st, st_state* s, int set) {
  res_t r = {true, false, NULL, 0, ""};
  if (set == 0) {
    flag_t on = 1;
    if (mysql_stmt_attr_set(st, STMT_ATTR_UPDATE_MAX_LENGTH, &on) != 0) die("attr_set", mysql_stmt_error(st));
  }
  if (mysql_stmt_execute(st) != 0) {
    r.ok = false; snprintf(r.note, sizeof r.note, "execute: %s", mysql_stmt_error(st)); return r;
  }
  if (mysql_stmt_store_result(st) != 0) {
    r.ok = false; snprintf(r.note, sizeof r.note, "store_result: %s", mysql_stmt_error(st)); return r;
  }
  MYSQL_RES* md = mysql_stmt_result_metadata(st);
  if (!md) {
    r.ok = false; snprintf(r.note, sizeof r.note, "result_metadata: %s", mysql_stmt_error(st)); return r;
  }
  MYSQL_FIELD* f = mysql_fetch_field_direct(md, 0);
  unsigned long maxlen = f->max_length;
  enum enum_field_types t = f->type;
  mysql_free_result(md);
  bind_string(st, s, MYSQL_TYPE_STRING, maxlen + 1);
  int rc = mysql_stmt_fetch(st);
  if (rc == 1 || rc == MYSQL_NO_DATA) {
    r.ok = false; snprintf(r.note, sizeof r.note, "fetch rc=%d: %s", rc, mysql_stmt_error(st)); return r;
  }
  r.is_null = s->rnull;
  if (!r.is_null) {
    r.len = s->rlen < s->buflen ? s->rlen : s->buflen;
    r.val = malloc(r.len + 1);
    memcpy(r.val, s->buf, r.len);
  }
  snprintf(r.note, sizeof r.note, "post=%s max_length=%lu reported_len=%lu rc=%s",
           type_name(t), maxlen, s->rlen, rc == MYSQL_DATA_TRUNCATED ? "TRUNCATED" : "0");
  drain(st);
  return r;
}

/* ---- cases -------------------------------------------------------------- */

typedef res_t (*strategy)(MYSQL_STMT*, st_state*, int);

#define MAXSETS 4
typedef struct {
  const char* name;
  int nsets;
  val_t sets[MAXSETS]; /* one parameter per set, SELECT ? AS x */
} vcase;

static vcase cases[16];
static int ncases;

static void init_cases(void) {
  memset(str300, 'x', 300);
  str300[300] = 0;
  int n = 0;
  cases[n++] = (vcase){"1.5", 1, {v_dbl(1.5)}};
  cases[n++] = (vcase){"0.1", 1, {v_dbl(0.1)}};
  cases[n++] = (vcase){"int42", 1, {v_int(42)}};
  cases[n++] = (vcase){"date", 1, {v_date()}};
  cases[n++] = (vcase){"str300", 1, {v_str(str300)}};
  cases[n++] = (vcase){"blob00ff", 1, {v_blob()}};
  cases[n++] = (vcase){"seq:NULL,1.5,42,NULL", 4, {v_null(), v_dbl(1.5), v_int(42), v_null()}};
  cases[n++] = (vcase){"seq:'abc',1.5", 2, {v_str("abc"), v_dbl(1.5)}};
  cases[n++] = (vcase){"seq:42,1.5", 2, {v_int(42), v_dbl(1.5)}};
  cases[n++] = (vcase){"seq:1.5,'abc'", 2, {v_dbl(1.5), v_str("abc")}};
  cases[n++] = (vcase){"-2.2250738585072014e-308", 1, {v_dbl(-2.2250738585072014e-308)}};
  ncases = n;
}

/* Runs every case with one strategy, prints details and one verdict line.
 * With `reprepare`, the statement is closed and prepared again
 * whenever a non-NULL parameter changes its kind from the previous non-NULL one. */
static void run_variant_ex(const char* id, const char* desc, strategy fn, bool reprepare) {
  char summary[2048] = "";
  int bad = 0, err = 0;
  printf("\n== %s: %s\n", id, desc);
  for (int c = 0; c < ncases; c++) {
    vcase* vc = &cases[c];
    MYSQL_STMT* st = prepare("SELECT ? AS x");
    st_state s;
    memset(&s, 0, sizeof s);
    bool case_ok = true, case_err = false;
    enum kind last = K_NULL;
    int first = 0;
    for (int k = 0; k < vc->nsets; k++) {
      enum kind kk = vc->sets[k].kind;
      if (reprepare && kk != K_NULL) {
        if (last != K_NULL && kk != last) {
          mysql_stmt_close(st);
          st = prepare("SELECT ? AS x");
          free(s.buf);
          memset(&s, 0, sizeof s);
          first = k;
          printf("  %-3s %-24s set%d re-prepared\n", id, vc->name, k);
        }
        last = kk;
      }
      if (bind_params(st, &vc->sets[k], 1)) die("bind_param", mysql_stmt_error(st));
      res_t r = fn(st, &s, k - first);
      bool m = r.ok && matches(&vc->sets[k], r.is_null, r.val, r.len);
      if (!r.ok) case_err = true;
      if (!m) case_ok = false;
      printf("  %-3s %-24s set%d %-18s -> %-26s %-5s %s\n", id, vc->name, k, val_label(&vc->sets[k]),
             r.ok ? shown(r.is_null, r.val, r.len) : "(error)", r.ok ? (m ? "OK" : "WRONG") : "ERROR", r.note);
      free(r.val);
    }
    mysql_stmt_close(st);
    free(s.buf);
    if (case_err) err++;
    else if (!case_ok) bad++;
    snprintf(summary + strlen(summary), sizeof summary - strlen(summary), "%s%s:%s",
             c ? " " : "", vc->name, case_err ? "ERROR" : case_ok ? "OK" : "WRONG");
  }
  printf("VERDICT %s %s: %s (%s)\n", id, desc, err ? "ERROR" : bad ? "WRONG" : "OK", summary);
}

static void run_variant(const char* id, const char* desc, strategy fn) { run_variant_ex(id, desc, fn, false); }

/* a, supplement: the reported length depends on the buffer, not on the value. */
static void buffer_sweep(void) {
  static const unsigned long sizes[] = {0, 1, 2, 3, 4, 8, 64};
  double ds[] = {1.5, 0.1};
  printf("\n== a-sweep: reported length of a DOUBLE fetched into a string buffer of n bytes\n");
  char summary[512] = "";
  bool full_at_zero = true, depends = false;
  unsigned long at_zero = 0;
  for (int di = 0; di < 2; di++) {
    unsigned long prev = (unsigned long)-1;
    for (size_t k = 0; k < sizeof sizes / sizeof sizes[0]; k++) {
      MYSQL_STMT* st = prepare("SELECT ? AS x");
      st_state s;
      memset(&s, 0, sizeof s);
      val_t v = v_dbl(ds[di]);
      if (bind_params(st, &v, 1)) die("bind_param", mysql_stmt_error(st));
      bind_string(st, &s, MYSQL_TYPE_STRING, sizes[k]);
      if (mysql_stmt_execute(st) != 0) die("execute", mysql_stmt_error(st));
      int rc = mysql_stmt_fetch(st);
      unsigned long shown_len = s.rlen < sizes[k] ? s.rlen : sizes[k];
      printf("  a-sweep %g buffer_length=%-3lu rc=%-9s reported_len=%-3lu buffer=%s\n", ds[di], sizes[k],
             rc == 0 ? "0" : rc == MYSQL_DATA_TRUNCATED ? "TRUNCATED" : "ERR", s.rlen, shown(false, s.buf ? s.buf : "", shown_len));
      if (sizes[k] == 0) at_zero = s.rlen;
      if (k == sizeof sizes / sizeof sizes[0] - 1 && at_zero != s.rlen) full_at_zero = false;
      if (prev != (unsigned long)-1 && prev != s.rlen) depends = true;
      prev = s.rlen;
      if (k == 0 || k == sizeof sizes / sizeof sizes[0] - 1)
        snprintf(summary + strlen(summary), sizeof summary - strlen(summary), "%s%g@%lu->len%lu",
                 summary[0] ? " " : "", ds[di], sizes[k], s.rlen);
      drain(st);
      mysql_stmt_close(st);
      free(s.buf);
    }
  }
  printf("VERDICT a-sweep an empty buffer reports the full length of a DOUBLE as string: %s; "
         "reported length depends on buffer_length: %s (value@buffer_length->reported length: %s)\n",
         full_at_zero ? "YES" : "NO", depends ? "YES" : "NO", summary);
}

/* b: prepare-time vs post-execute metadata. */
static enum enum_field_types b_execute(MYSQL_STMT* st, const val_t* first, int nparams, char* desc, size_t n) {
  val_t ps[MAXP];
  for (int p = 0; p < nparams; p++) ps[p] = *first;
  if (nparams == 3 && first->kind != K_NULL) ps[0] = v_int(1);
  if (bind_params(st, ps, nparams)) die("bind_param", mysql_stmt_error(st));
  if (mysql_stmt_execute(st) != 0) {
    snprintf(desc, n, "ERROR(%s)", mysql_stmt_error(st));
    return (enum enum_field_types)-1;
  }
  MYSQL_RES* md = mysql_stmt_result_metadata(st);
  if (!md) {
    snprintf(desc, n, "ERROR(result_metadata: %s)", mysql_stmt_error(st));
    drain(st);
    return (enum enum_field_types)-1;
  }
  MYSQL_FIELD* f = mysql_fetch_field_direct(md, 0);
  enum enum_field_types t = f->type;
  snprintf(desc, n, "%s/cs%u/len%lu/dec%u", type_name(t), f->charsetnr, f->length, f->decimals);
  mysql_free_result(md);
  if (mysql_stmt_store_result(st) != 0) {
    snprintf(desc, n, "ERROR(store_result: %s)", mysql_stmt_error(st));
    mysql_stmt_free_result(st);
    return (enum enum_field_types)-1;
  }
  drain(st);
  return t;
}

static bool is_int_type(enum enum_field_types t) {
  return t == MYSQL_TYPE_TINY || t == MYSQL_TYPE_SHORT || t == MYSQL_TYPE_LONG || t == MYSQL_TYPE_INT24 ||
         t == MYSQL_TYPE_LONGLONG;
}

static void metadata_variant(const char* sql, int nparams) {
  /* Parameter sets; for IF(?, ?, ?) the condition is 1 unless the set is NULL. */
  val_t firsts[] = {v_null(), v_dbl(1.5), v_int(42), v_null(), v_str("abc"), v_blob()};
  int nsets = (int)(sizeof firsts / sizeof firsts[0]);
  char desc[128], prep[64];
  MYSQL_STMT* st = prepare(sql);
  MYSQL_RES* md = mysql_stmt_result_metadata(st);
  if (md) {
    MYSQL_FIELD* f = mysql_fetch_field_direct(md, 0);
    snprintf(prep, sizeof prep, "%s/cs%u/len%lu", type_name(f->type), f->charsetnr, f->length);
    mysql_free_result(md);
  } else snprintf(prep, sizeof prep, "nometa");
  printf("\n== b: %s\n  b prepare-time: %s\n", sql, prep);

  /* One statement, executed with each set in turn. */
  char reuse[512] = "";
  enum enum_field_types after[8], fresh[8];
  for (int k = 0; k < nsets; k++) {
    after[k] = b_execute(st, &firsts[k], nparams, desc, sizeof desc);
    printf("  b reused set%d %-12s post-execute: %s\n", k, val_label(&firsts[k]), desc);
    snprintf(reuse + strlen(reuse), sizeof reuse - strlen(reuse), "%s%s->%s", k ? " " : "", val_label(&firsts[k]),
             after[k] == (enum enum_field_types)-1 ? "ERROR" : type_name(after[k]));
  }
  mysql_stmt_close(st);

  /* A fresh statement for each set. */
  char fr[512] = "";
  for (int k = 0; k < nsets; k++) {
    if (k == 3) { fresh[k] = fresh[0]; continue; } /* same as set 0 */
    st = prepare(sql);
    fresh[k] = b_execute(st, &firsts[k], nparams, desc, sizeof desc);
    mysql_stmt_close(st);
    printf("  b fresh  set%d %-12s post-execute: %s\n", k, val_label(&firsts[k]), desc);
    snprintf(fr + strlen(fr), sizeof fr - strlen(fr), "%s%s->%s", fr[0] ? " " : "", val_label(&firsts[k]),
             fresh[k] == (enum enum_field_types)-1 ? "ERROR" : type_name(fresh[k]));
  }

  bool follows = fresh[1] == MYSQL_TYPE_DOUBLE && is_int_type(fresh[2]);
  bool sticky = false;
  for (int k = 1; k < nsets; k++)
    if (k != 3 && after[k] != fresh[k]) sticky = true;
  bool null_keeps = after[3] == after[2] && after[3] != MYSQL_TYPE_NULL;
  printf("VERDICT b %s: prepare-time %s; fresh statement %s; reused statement %s; NULL set %s "
         "(fresh: %s; reused: %s)\n",
         sql, prep, follows ? "FOLLOWS-PARAMS" : "DOES-NOT-FOLLOW", sticky ? "STICKY" : "FOLLOWS-PARAMS",
         null_keeps ? "KEEPS-PREVIOUS" : "REPORTS-OWN-TYPE", fr, reuse);
}

int main(void) {
  init_cases();
  conn = mysql_init(NULL);
  if (!conn) die("mysql_init", "out of memory");
  const char* plugin_dir = getenv("EXP_PLUGIN_DIR");
  if (plugin_dir && *plugin_dir) mysql_options(conn, MYSQL_PLUGIN_DIR, plugin_dir);
  const char* user = getenv("EXP_USER");
  if (!user || !*user) user = getenv("USER");
  const char* sock = getenv("EXP_SOCKET");
  if (!mysql_real_connect(conn, "localhost", user, "", NULL, 0, sock && *sock ? sock : NULL, 0))
    die("mysql_real_connect", mysql_error(conn));
  printf("client: %s %s\nserver: %s\n", CLIENT_FLAVOR, mysql_get_client_info(), mysql_get_server_info(conn));

  run_variant("a", "empty string buffer + fetch_column (RMariaDB main)", run_a);
  buffer_sweep();
  metadata_variant("SELECT ? AS x", 1);
  metadata_variant("SELECT ? + 1 AS x", 1);
  metadata_variant("SELECT IF(?, ?, ?) AS x", 3);
  run_variant("c1", "256-byte string buffer, refetch if longer", run_c1);
  run_variant("c2", "rebind with post-execute type after each execute", run_c2);
  run_variant("c3", "STMT_ATTR_UPDATE_MAX_LENGTH + store_result", run_c3);
  run_variant("c4", "empty buffer, refetch with at least 64 bytes", run_c4);
  run_variant_ex("c5", "c2 plus re-prepare when a parameter changes its type", run_c2, true);

  mysql_close(conn);
  return 0;
}
