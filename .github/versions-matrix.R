# The Linux combos run on ubuntu-26.04, in line with the workflow template.
#
# "MySQL server, MariaDB client" is gone: on Ubuntu 26.04 the `mysql-server`
# package declares `Conflicts: mariadb-common`, and `mariadb-common` is pulled
# in by `libmariadb-dev`, so a MySQL server and a MariaDB client cannot be
# installed side by side anymore.
# The flags go through `env`, which the workflow writes to $GITHUB_ENV before
# the custom actions run: composite actions cannot read the `matrix` context.
mysql_combos <- data.frame(
  os = c("macos-latest", "macos-latest", "ubuntu-26.04", "ubuntu-26.04", "ubuntu-26.04"),
  r = "release",
  env = c(
    "RMARIADB_FORCE_MARIADBCONFIG=1",
    "RMARIADB_FORCE_MYSQLCONFIG=1\nRMARIADB_CI_MYSQL_CLIENT=true",
    "RMARIADB_FORCE_MYSQLCONFIG=1\nRMARIADB_CI_MYSQL_CLIENT=true\nRMARIADB_CI_MYSQL_SERVER=true",
    "RMARIADB_FORCE_MYSQLCONFIG=1\nRMARIADB_CI_MYSQL_CLIENT=true",
    ""
  ),
  desc = c("mariadb_config", "mysql_config", "MySQL server", "MariaDB server, MySQL client", "MariaDB server + client")
)
windows_versions <- data.frame(os = "windows-latest", r = r_versions[4:5])
list(mysql_combos, windows_versions)
