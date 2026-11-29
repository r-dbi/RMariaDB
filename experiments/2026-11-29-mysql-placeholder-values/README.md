# Placeholder values fetched through a string buffer

*What it measures:*
how libmariadb and libmysqlclient report and convert the value of a `?` placeholder column, such as `SELECT ? AS x`,
when the result is bound as a string with an empty buffer and refetched with `mysql_stmt_fetch_column()`, as RMariaDB's `src/MariaRow.cpp` does;
what type the prepare-time and post-execute metadata report for such columns;
and which plain-C fetch strategies return the correct value.

*When and on what:*
2026-11-29, GitHub Actions `ubuntu-26.04` (image 20261122.9.1), gcc 15.2.0, in [run 46290841620](https://github.com/r-dbi/RMariaDB/actions/runs/46290841620), reproduced unchanged in [run 46291919028](https://github.com/r-dbi/RMariaDB/actions/runs/46291919028).
Servers: MariaDB 11.8.10 from ankane/setup-mariadb and MySQL 8.4.13 from ankane/setup-mysql.
Clients: libmysqlclient 8.4.13 from Ubuntu, and libmariadb (Connector/C) 3.4.12 from the MariaDB repository on the MariaDB runner and 3.4.9 from Ubuntu on the MySQL runner.

*What it supports:*
[r-dbi/RMariaDB#638](https://github.com/r-dbi/RMariaDB/issues/638), where `SELECT ? AS x` with a DOUBLE parameter of 1.5 returns `""` on MySQL 8.4 with libmysqlclient.

## Findings

**The empty buffer is the root cause, and it hits both clients on both servers.**
When the column arrives as DOUBLE and is bound as `MYSQL_TYPE_STRING`, the client formats the number to fit `buffer_length`,
and the length it reports is that of the text that fits, not of the full text.
With `buffer_length` 0, 1.5 reports length 0 without a truncation flag, so the refetch is skipped and the value is `""`.
0.1 reports length 1, and the refetch with a 1-byte buffer gives `"0"`.
The hypothesis that the reported length is 0 is confirmed for 1.5;
in general the reported length depends on the buffer, so a refetch at the reported length cannot recover a number.
Integers, dates, strings and blobs report their full length and come back right.
From `output-MySQL-libmysqlclient.txt`, the same on all four combinations:

```
  a   1.5                      set0 1.5                -> ''                         WRONG rc=0 reported_len=0 error=0 post=DOUBLE/cs63/len23
  a   0.1                      set0 0.10000000000000001 -> '0'                        WRONG rc=TRUNCATED reported_len=1 error=1 post=DOUBLE/cs63/len23
  a   int42                    set0 42                 -> '42'                       OK    rc=TRUNCATED reported_len=2 error=1 post=LONGLONG/cs63/len21
  a-sweep 1.5 buffer_length=0   rc=0         reported_len=0   buffer=''
  a-sweep 1.5 buffer_length=1   rc=0         reported_len=1   buffer='2'
  a-sweep 1.5 buffer_length=3   rc=0         reported_len=3   buffer='1.5'
  a-sweep 0.1 buffer_length=0   rc=TRUNCATED reported_len=1   buffer=''
```

**MySQL reports `?` as VAR_STRING at prepare time, and the real type only after execution.**
A fresh statement reports DOUBLE for 1.5 and LONGLONG for 42 after execution,
and VAR_STRING with a text collation for a blob, so a blob parameter is reported as a non-binary string.
`? + 1` is LONGLONG at prepare time.
MariaDB reports NULL at prepare time for `?` and `IF(?, ?, ?)`, DOUBLE for `? + 1`, and after execution the type of each parameter.
For `?`, a NULL stays NULL and a blob is BLOB; for `IF(?, ?, ?)`, a NULL is STRING and a blob is TINY_BLOB.
From `output-MySQL-libmysqlclient.txt` and `output-MariaDB-libmariadb.txt`:

```
  b prepare-time: VAR_STRING/cs255/len65532
  b fresh  set1 1.5          post-execute: DOUBLE/cs63/len23/dec31
  b fresh  set2 42           post-execute: LONGLONG/cs63/len21/dec0
  b fresh  set5 blob(00ff)   post-execute: VAR_STRING/cs255/len65532/dec31

  b prepare-time: NULL/cs63/len0
  b reused set0 NULL         post-execute: NULL/cs63/len0/dec0
  b reused set5 blob(00ff)   post-execute: BLOB/cs63/len2/dec39
```

**A reused statement on MySQL keeps its type, and converts later parameters to it.**
Once a statement has run with 1.5, every later execution reports DOUBLE, for 42, NULL, `'abc'` and a blob alike,
and a NULL first set reports the prepare-time type.
A switch from 42 to 1.5 widens the type to DOUBLE, but a switch from 1.5 to `'abc'` returns `0` with every fetch strategy:
the server sends a DOUBLE, so no client-side fix can recover the string.
MariaDB follows each set in a reused statement.
From `output-MySQL-libmysqlclient.txt` and `output-MySQL-libmariadb.txt`:

```
  b reused set2 42           post-execute: DOUBLE/cs63/len23/dec31
  b reused set3 NULL         post-execute: DOUBLE/cs63/len23/dec31
  b reused set4 'abc'        post-execute: DOUBLE/cs63/len23/dec31
  c2  seq:1.5,'abc'            set1 'abc'              -> '0'                        WRONG post=DOUBLE/cs63 bound_as=DOUBLE
  c5  seq:1.5,'abc'            set1 re-prepared
  c5  seq:1.5,'abc'            set1 'abc'              -> 'abc'                      OK    post=VAR_STRING/cs45 bound_as=STRING
```

**Fixes, per server and client.**
Each was run on 1.5, 0.1, 42, a date, a 300-character string, a blob `00 ff`, -2.2250738585072014e-308,
and the sequences NULL, 1.5, 42, NULL; `'abc'`, 1.5; 42, 1.5; and 1.5, `'abc'` on one statement.

- a, the empty buffer as on main: WRONG on all four combinations, for every DOUBLE.
- c1, a 256-byte string buffer with a refetch for longer values: OK on both MariaDB combinations;
  on both MySQL combinations OK except 1.5 then `'abc'`.
- c2, binding the result after each execution with the post-execute type: the same as c1.
- c3, `STMT_ATTR_UPDATE_MAX_LENGTH` with `mysql_stmt_store_result()` and a buffer of `max_length`: the same as c1.
  For a DOUBLE, `max_length` is an upper bound, 331 with libmysqlclient and 300 with libmariadb, not the length of the value.
- c4, the empty buffer as on main, but a refetch with at least 64 bytes: the same as c1.
  It relies on a DOUBLE as text staying within 64 bytes; the longest tested, -2.2250738585072014e-308, has 24.
- c5, c2 plus preparing the statement again when a non-NULL parameter changes its type: OK on all four combinations, for every case.

```
VERDICT c4 empty buffer, refetch with at least 64 bytes: WRONG (1.5:OK 0.1:OK int42:OK date:OK str300:OK blob00ff:OK seq:NULL,1.5,42,NULL:OK seq:'abc',1.5:OK seq:42,1.5:OK seq:1.5,'abc':WRONG -2.2250738585072014e-308:OK)
VERDICT c5 c2 plus re-prepare when a parameter changes its type: OK (1.5:OK 0.1:OK int42:OK date:OK str300:OK blob00ff:OK seq:NULL,1.5,42,NULL:OK seq:'abc',1.5:OK seq:42,1.5:OK seq:1.5,'abc':OK -2.2250738585072014e-308:OK)
```

Not covered: FLOAT, DECIMAL, TIME and DATETIME parameters, and RMariaDB itself, whose type mapping decides which binding a column gets.

## Method

[`repro.c`](repro.c) is one C program that builds against either client.
It connects through the server's Unix socket as the runner's user, which both ankane actions create with an empty password,
and runs every variant on `SELECT ? AS x`, preparing a statement per case and executing it once per parameter set.
Each variant prints a detail line per execution, with the value, the reported length, the truncation flag and the post-execute type,
and one `VERDICT` line.
Variant b executes `?`, `? + 1` and `IF(?, ?, ?)` with the sets NULL, 1.5, 42, NULL, `'abc'` and a blob, on one reused statement and on a fresh statement per set.

The workflow [`workflow.yaml`](workflow.yaml) runs it on the matrix of server and client.
It installs libmysqlclient with `libmysqlclient-dev`, and unpacks `libmariadb3` and `libmariadb-dev` with `apt-get download` and `dpkg -x`,
since `libmariadb-dev` conflicts with Ubuntu's `mysql-server` on 26.04.
The verdicts go to the job summary.
The `output-*.txt` files beside this page are the program's output in that run, copied from the job logs.

## Replicate

Copy [`workflow.yaml`](workflow.yaml) to `.github/workflows/experiment-638.yaml` on a branch, the name its `paths` filter expects, set that branch in its `on: push` trigger, push, and read the job summaries.
Each job takes under a minute.
Against a local server, build with either client and run:

```sh
gcc -std=c11 -D_DEFAULT_SOURCE -o repro repro.c $(pkg-config --cflags --libs libmariadb)
gcc -std=c11 -D_DEFAULT_SOURCE -o repro repro.c $(pkg-config --cflags --libs mysqlclient)
EXP_SOCKET=/run/mysqld/mysqld.sock EXP_USER=$USER ./repro
```

`EXP_PLUGIN_DIR` points libmariadb at its plugins where they are not in the compiled-in directory,
which MySQL's `caching_sha2_password` needs.
