# Experiments

Records of measurements too expensive to re-derive, one directory per run, named `YYYY-MM-DD-<topic>/`.
Each directory's `README.md` says what it measures, when and on what, and the issue it supports.
The change that adds a directory adds its line here.

- [`2026-11-29-mysql-placeholder-values/`](2026-11-29-mysql-placeholder-values/README.md):
  placeholder values fetched through an empty string buffer, and plain-C fixes, on MariaDB and MySQL with libmariadb and libmysqlclient ([#638](https://github.com/r-dbi/RMariaDB/issues/638)).
