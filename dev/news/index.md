# Changelog

## RMariaDB 1.3.5.9007 (2026-11-28)

### Chore

- Tidy DESCRIPTION with usethis::use_tidy_description()
  ([\#575](https://github.com/r-dbi/RMariaDB/issues/575)).

### Continuous integration

- Sync the workflows with cynkra/cynkratemplate
  ([\#574](https://github.com/r-dbi/RMariaDB/issues/574)).

## RMariaDB 1.3.5.9006 (2026-11-27)

### Continuous integration

- Sync the workflows with cynkra/cynkratemplate
  ([\#572](https://github.com/r-dbi/RMariaDB/issues/572)).

## RMariaDB 1.3.5.9005 (2026-10-11)

### Chore

- Auto-update from GitHub Actions
  ([\#570](https://github.com/r-dbi/RMariaDB/issues/570)).

## RMariaDB 1.3.5.9004 (2026-09-27)

### Bug fixes

#### ci

- Restore the custom `before-install` and `after-install` actions
  ([\#569](https://github.com/r-dbi/RMariaDB/issues/569)).

### Continuous integration

- Run coverage checks after pkgdown push.

### Testing

- Drop the astyle formatting test
  ([\#567](https://github.com/r-dbi/RMariaDB/issues/567)).

### Uncategorized

- Feat(ci): Render `README.md` and `index.md` in CI
  (cynkra/cynkratemplate#118).

- Refactor(ci): Serve the revdep scripts with the actions instead of
  copying them (cynkra/cynkratemplate#149).

- Feat(ci): Report coverage on pull requests from this repository
  (cynkra/cynkratemplate#146).

- Ci: Bound every job with `timeout-minutes`
  (cynkra/cynkratemplate#144).

- Fix(revdep2): Let a slice with no packages check nothing instead of
  failing (cynkra/cynkratemplate#150).

- Feat: Build a binary package in every check job and share it as an
  artifact (cynkra/cynkratemplate#141).

- Fix(ci): Collect the fleet’s workflow fixes after the move to central
  actions (cynkra/cynkratemplate#139).

## RMariaDB 1.3.5.9003 (2026-09-15)

### Documentation

- Break lines at meaning boundaries
  ([\#559](https://github.com/r-dbi/RMariaDB/issues/559)).

- Drop the branch from the coverage badge
  ([\#558](https://github.com/r-dbi/RMariaDB/issues/558)).

- Use [`pak::pak()`](https://pak.r-lib.org/reference/pak.html) for the
  development install
  ([\#556](https://github.com/r-dbi/RMariaDB/issues/556)).

## RMariaDB 1.3.5.9002 (2026-09-13)

### Chore

- Remove Copilot setup steps.

### Uncategorized

- Refactor(ci): Serve the actions from this repository instead of
  copying them (cynkra/cynkratemplate#121).

- Refactor(ci): Move every script out of the workflows and into a named
  action (cynkra/cynkratemplate#120).

- Refactor(ci): Make an action of what the workflows say more than once.

- Refactor(ci): Move every script that could change out of the
  workflows.

- Refactor(ci): Extract the last three scripts, which only a named
  action can hold.

- Fix(ci): Keep the raw name expression out of the running job’s step
  list (cynkra/cynkratemplate#119).

- Fix(fledge): Push the bump to the default branch wherever that is
  allowed (cynkra/cynkratemplate#117).

## RMariaDB 1.3.5.9001 (2026-09-13)

### Chore

- Record the v1.3.5 release on the mainline
  ([\#429](https://github.com/r-dbi/RMariaDB/issues/429)).

## RMariaDB 1.3.4.9024 (2026-09-13)

### Bug fixes

#### ci

- Drop the ARM64 Windows entry, which has no MariaDB server
  ([\#555](https://github.com/r-dbi/RMariaDB/issues/555)).

### Features

#### ci

- Align the `revdep2`, `revdep4` and `revdepx` subsystems with
  `rigraph`.

### Uncategorized

- Perf(revdepx): Compile the revdeps’ checks through ccache.

- Fix(ci): Survive an archived CRAN package, and install it from where
  it still lives.

- Ci: Fail the roxygenize step on roxygen2 warnings
  ([\#111](https://github.com/r-dbi/RMariaDB/issues/111)).

## RMariaDB 1.3.4.9023 (2026-09-05)

### Bug fixes

#### ci

- Backport kit fixes from `rigraph`, `duckdb-r` and `dm`.

## RMariaDB 1.3.4.9022 (2026-08-08)

### Continuous integration

- Wrap the commit status update into an action.

- Route ccache through one-word compiler wrappers on Unix.

- Name every step and restore the log entry `setup-pandoc` swallows.

## RMariaDB 1.3.4.9021 (2026-08-06)

### Continuous integration

- Add sharded `revdep2` workflow.

### Uncategorized

- Ci: Harden `workflow_run` workflows against untrusted pull requests
  ([\#106](https://github.com/r-dbi/RMariaDB/issues/106)).

- Ci: Pin third-party actions to commits and let Renovate keep them
  pinned ([\#105](https://github.com/r-dbi/RMariaDB/issues/105)).

## RMariaDB 1.3.4.9020 (2026-08-05)

### Chore

- Auto-update from GitHub Actions
  ([\#550](https://github.com/r-dbi/RMariaDB/issues/550)).

### Continuous integration

- Remove unused pr-commands workflow.

### Uncategorized

- Ci: Give every workflow and job an explicit `permissions` block
  ([\#103](https://github.com/r-dbi/RMariaDB/issues/103)).

- Ci: Pass workflow context through the environment, not into script
  text ([\#102](https://github.com/r-dbi/RMariaDB/issues/102)).

- Ci: Add a Windows arm64 (`windows-11-arm`) check on R-release
  ([\#99](https://github.com/r-dbi/RMariaDB/issues/99)).

## RMariaDB 1.3.4.9019 (2026-07-28)

### Bug fixes

#### ci

- Emit empty package matrix when there are no (rev)deps.

### Continuous integration

- Adapt database setup to what ankane’s actions offer on Ubuntu 26.04
  ([\#548](https://github.com/r-dbi/RMariaDB/issues/548)).

- Lock down `format-suggest` egress (audit → block).

- Run on Ubuntu 26.04.

- Align workflows with template.

### Uncategorized

- Ci: Run all smoke-test checks even when one fails
  ([\#97](https://github.com/r-dbi/RMariaDB/issues/97)).

- Ci: Apply matrix `env` vars in the workflow, not in custom actions
  ([\#95](https://github.com/r-dbi/RMariaDB/issues/95)).

- Ci: Link the responsible workflow run in snapshot update PRs
  ([\#96](https://github.com/r-dbi/RMariaDB/issues/96)).

- Ci: Harden `format-suggest` against `pull_request_target` pwn requests
  ([\#93](https://github.com/r-dbi/RMariaDB/issues/93)).

## RMariaDB 1.3.4.9018 (2026-07-02)

### Chore

- Auto-update from GitHub Actions
  ([\#538](https://github.com/r-dbi/RMariaDB/issues/538)).

## RMariaDB 1.3.4.9017 (2026-05-24)

### Continuous integration

- Update ccache-action reference.

- Bump action version.

## RMariaDB 1.3.4.9016 (2026-05-16)

- Ci: Unify fledge.yaml across cynkratemplate and fledge
  ([\#86](https://github.com/r-dbi/RMariaDB/issues/86)).

## RMariaDB 1.3.4.9015 (2026-05-13)

### Chore

- Add ccache to `.gitignore` and `.Rbuildignore`.

### Continuous integration

- Create snapshot update PR against correct branch.

- Add reference to `/apply-patch` workflow in commit message.

- Clarify rationale for not deploying on schedule.

- Only run fledge on pushes to main.

- Tweak fledge workflow and ccache action.

## RMariaDB 1.3.4.9014 (2026-05-06)

### Continuous integration

- Cosmetics.

- Bump action versions.

- Align fledge workflow.

- Harmonize.

## RMariaDB 1.3.4.9013 (2026-05-04)

### Chore

- Auto-update from GitHub Actions
  ([\#524](https://github.com/r-dbi/RMariaDB/issues/524)).

## RMariaDB 1.3.4.9012 (2026-04-25)

### Chore

- Auto-update from GitHub Actions
  ([\#522](https://github.com/r-dbi/RMariaDB/issues/522)).

## RMariaDB 1.3.4.9011 (2026-04-24)

### Chore

- Auto-update from GitHub Actions
  ([\#434](https://github.com/r-dbi/RMariaDB/issues/434)).

## RMariaDB 1.3.4.9010 (2026-03-12)

### Chore

- Auto-update from GitHub Actions
  ([\#432](https://github.com/r-dbi/RMariaDB/issues/432)).

## RMariaDB 1.3.4.9009 (2026-03-08)

### Chore

- Auto-update from GitHub Actions
  ([\#430](https://github.com/r-dbi/RMariaDB/issues/430)).

## RMariaDB 1.3.5 (2026-02-05)

### Bug fixes

- Correctly return `TIME` values before the epoch
  ([@JoelNWilkins](https://github.com/JoelNWilkins),
  [\#421](https://github.com/r-dbi/RMariaDB/issues/421)).

### Chore

- Remove plogr ([\#428](https://github.com/r-dbi/RMariaDB/issues/428)).

- Format C++ code with clang-format.

## RMariaDB 1.3.4 (2025-02-24)

### Windows

- Use mariadbclient from Rtools if available
  ([\#383](https://github.com/r-dbi/RMariaDB/issues/383)).

### Bug fixes

- Adjust datetime format in
  [`dbQuoteLiteral()`](https://dbi.r-dbi.org/reference/dbQuoteLiteral.html)
  for `MySQLConnection` ([@jjaeschke](https://github.com/jjaeschke),
  [\#353](https://github.com/r-dbi/RMariaDB/issues/353)).

## RMariaDB 1.3.3 (2024-11-18)

### Bug fixes

- [`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html)
  removes the `def` catalog component again, regression introduced in
  RMariaDB 1.3.1 ([\#337](https://github.com/r-dbi/RMariaDB/issues/337),
  [\#339](https://github.com/r-dbi/RMariaDB/issues/339)).

### Features

- Add back SSL support for MariaDB 5.5.68
  ([@d-hansen](https://github.com/d-hansen),
  [\#336](https://github.com/r-dbi/RMariaDB/issues/336),
  [\#338](https://github.com/r-dbi/RMariaDB/issues/338)).

## RMariaDB 1.3.2 (2024-05-26)

### Features

- Improve enforcement of SSL for
  [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) and
  the output when printing connections
  ([@d-hansen](https://github.com/d-hansen),
  [\#328](https://github.com/r-dbi/RMariaDB/issues/328)).
- Breaking change: Avoid appending a numeric suffix to duplicate column
  names ([\#321](https://github.com/r-dbi/RMariaDB/issues/321),
  [\#327](https://github.com/r-dbi/RMariaDB/issues/327)).
- Breaking change: Deprecate `dbConnect(groups = )` in favor of
  `dbConnect(group = )`, with a warning and compatibility code
  ([@rorynolan](https://github.com/rorynolan),
  [\#258](https://github.com/r-dbi/RMariaDB/issues/258)).

### Bug fixes

- [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  and
  [`dbAppendTable()`](https://dbi.r-dbi.org/reference/dbAppendTable.html)
  on a connection with `load_data_local_infile = TRUE` uses the
  `utf8mb4` instead of the more restricted `utf8mb3` encoding
  ([@ecoffingould](https://github.com/ecoffingould),
  [\#332](https://github.com/r-dbi/RMariaDB/issues/332),
  [\#333](https://github.com/r-dbi/RMariaDB/issues/333)).
- [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) can
  enable SSL based on `client_flag` again
  ([@d-hansen](https://github.com/d-hansen),
  [\#322](https://github.com/r-dbi/RMariaDB/issues/322)).
- Fix
  [`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html)
  for [`Id()`](https://dbi.r-dbi.org/reference/Id.html) objects
  ([\#323](https://github.com/r-dbi/RMariaDB/issues/323)).

### Chore

- Improve
  [`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html)
  for [`Id()`](https://dbi.r-dbi.org/reference/Id.html) objects
  ([\#324](https://github.com/r-dbi/RMariaDB/issues/324)).
- Avoid deprecated `mysql_ssl_set()`
  ([\#319](https://github.com/r-dbi/RMariaDB/issues/319)).

### Continuous integration

- Turn off Windows for now
  ([\#326](https://github.com/r-dbi/RMariaDB/issues/326)).

### Documentation

- Use dbitemplate ([@maelle](https://github.com/maelle),
  [\#320](https://github.com/r-dbi/RMariaDB/issues/320)).

### Testing

- Test for quoting columns with
  [`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html)
  ([@dpprdan](https://github.com/dpprdan),
  [\#254](https://github.com/r-dbi/RMariaDB/issues/254),
  [\#255](https://github.com/r-dbi/RMariaDB/issues/255)).

## RMariaDB 1.3.1 (2023-10-26)

### Features

- Support `dbSendStatement(immediate = TRUE)` and
  `dbExecute(immediate = TRUE)`, needs `CLIENT_MULTI_STATEMENTS`
  ([\#147](https://github.com/r-dbi/RMariaDB/issues/147),
  [\#312](https://github.com/r-dbi/RMariaDB/issues/312)).

### Bug fixes

- Fix memory leak
  ([\#309](https://github.com/r-dbi/RMariaDB/issues/309),
  [\#311](https://github.com/r-dbi/RMariaDB/issues/311)).
- Fix compilation on CentOS 7
  ([\#310](https://github.com/r-dbi/RMariaDB/issues/310)).
- `dbConnection(groups = )` works as documented again, regression
  introduced in RMariaDB 1.3.0 ([@pekkarr](https://github.com/pekkarr),
  [\#306](https://github.com/r-dbi/RMariaDB/issues/306)).

### Documentation

- Update docs for client flags
  ([\#313](https://github.com/r-dbi/RMariaDB/issues/313)).

## RMariaDB 1.3.0 (2023-10-08)

### Features

- Connections now inherit from `"MySQLConnection"` if a MySQL server is
  detected (server version \< 10.0 or server description contains
  `"MariaDB"`). The new `mysql` argument to
  [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) allows
  overriding the autodetection
  ([\#303](https://github.com/r-dbi/RMariaDB/issues/303)).
- Use string as default for JSON
  ([\#296](https://github.com/r-dbi/RMariaDB/issues/296)) and all
  unknown column types
  ([@LeeMendelowitz](https://github.com/LeeMendelowitz),
  [\#260](https://github.com/r-dbi/RMariaDB/issues/260)).
- Support `TIME` columns with subsecond precision
  ([@renkun-ken](https://github.com/renkun-ken),
  [\#288](https://github.com/r-dbi/RMariaDB/issues/288),
  [\#289](https://github.com/r-dbi/RMariaDB/issues/289)).

### Documentation

- Better `MAX_NO_FIELD_TYPES` error message.

### Chore

- Update Windows libs to new location
  ([\#301](https://github.com/r-dbi/RMariaDB/issues/301)).
- Replace Rcpp by cpp11 ([@Antonov548](https://github.com/Antonov548),
  [\#286](https://github.com/r-dbi/RMariaDB/issues/286)).
- Add decor as a dependency.

### Testing

- Skip tests if packages are not available
  ([\#304](https://github.com/r-dbi/RMariaDB/issues/304)).
- Use testthat edition 3
  ([\#285](https://github.com/r-dbi/RMariaDB/issues/285)).

## RMariaDB 1.2.2 (2022-06-19)

### Features

- [`dbAppendTable()`](https://dbi.r-dbi.org/reference/dbAppendTable.html)
  accepts `Id` ([\#262](https://github.com/r-dbi/RMariaDB/issues/262),
  [@renkun-ken](https://github.com/renkun-ken)).

- [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) gains
  `reconnect` argument that sets the `MYSQL_OPT_RECONNECT` option
  ([\#261](https://github.com/r-dbi/RMariaDB/issues/261),
  [@renkun-ken](https://github.com/renkun-ken)).

### Bug fixes

- Actually enable `LOAD LOCAL INFILE` by setting the
  `MYSQL_OPT_LOCAL_INFILE` flag
  ([\#265](https://github.com/r-dbi/RMariaDB/issues/265),
  [\#267](https://github.com/r-dbi/RMariaDB/issues/267)).

## RMariaDB 1.2.1 (2021-12-20)

### Features

- Upgrade to mariadb-connector-c 3.2.5 on Windows, with built-in support
  for the `caching_sha2_password` plugin
  ([\#134](https://github.com/r-dbi/RMariaDB/issues/134),
  [\#248](https://github.com/r-dbi/RMariaDB/issues/248),
  [@jeroen](https://github.com/jeroen)).

### Internal

- Make method definition more similar to S3. All
  [`setMethod()`](https://rdrr.io/r/methods/setMethod.html) calls refer
  to top-level functions
  ([\#250](https://github.com/r-dbi/RMariaDB/issues/250)).

## RMariaDB 1.2.0 (2021-12-12)

### Features

- BLOBs are returned as
  [`blob::blob()`](https://blob.tidyverse.org/reference/blob.html)
  objects ([\#126](https://github.com/r-dbi/RMariaDB/issues/126),
  [\#243](https://github.com/r-dbi/RMariaDB/issues/243)).
- [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  and
  [`dbAppendTable()`](https://dbi.r-dbi.org/reference/dbAppendTable.html)
  are much faster thanks to `LOAD DATA LOCAL INFILE`. To activate this,
  `load_data_local_infile = TRUE` must be passed to
  [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html). The
  readr package is required
  ([\#11](https://github.com/r-dbi/RMariaDB/issues/11),
  [\#223](https://github.com/r-dbi/RMariaDB/issues/223)).

### Bug fixes

- Writing dates prior to 1970 no longer crashes on Windows
  ([\#232](https://github.com/r-dbi/RMariaDB/issues/232),
  [\#245](https://github.com/r-dbi/RMariaDB/issues/245)).

### Internal

- Add test for reading and writing JSON data type as string
  ([\#127](https://github.com/r-dbi/RMariaDB/issues/127),
  [\#246](https://github.com/r-dbi/RMariaDB/issues/246)).
- Update for compatibility with DBItest 1.7.2
  ([\#228](https://github.com/r-dbi/RMariaDB/issues/228)).

## RMariaDB 1.1.2 (2021-09-06)

### Licensing

- RMariaDB is now licensed under the MIT license
  ([\#213](https://github.com/r-dbi/RMariaDB/issues/213)).

### Features

- [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html)
  normalizes all input paths
  ([\#197](https://github.com/r-dbi/RMariaDB/issues/197),
  [@twentytitus](https://github.com/twentytitus)).
- [`dbDataType()`](https://rmariadb.r-dbi.org/dev/reference/dbDataType.md)
  returns `TIME(6)` for `difftime`, and `DATETIME(6)` for `POSIXt`
  columns, to create columns with microsecond precision by default
  ([\#214](https://github.com/r-dbi/RMariaDB/issues/214)).

### Documentation

- Now referring to the `libmariadb-dev` Debian/Ubuntu package in
  documentation and configuration scripts
  ([\#219](https://github.com/r-dbi/RMariaDB/issues/219)).
- [`?dbConnect`](https://dbi.r-dbi.org/reference/dbConnect.html) gains a
  section on secure passwords and the `.mylogin.cnf` file
  ([\#156](https://github.com/r-dbi/RMariaDB/issues/156)).

### Internal

- Test MySQL and MariaDB Server and client libraries in all combinations
  on GitHub Actions
  ([\#224](https://github.com/r-dbi/RMariaDB/issues/224)).

- The `configure` script now queries the `RMARIADB_FORCE_MARIADBCONFIG`
  and `RMARIADB_FORCE_MYSQLCONFIG` environment variables to force use of
  `mariadb_config` or `mysql_config`, respectively
  ([\#218](https://github.com/r-dbi/RMariaDB/issues/218)).

## RMariaDB 1.1.1 (2021-04-12)

### Bug fixes

- `NULL` is mapped to `NA` for `bit(1)` columns
  ([\#201](https://github.com/r-dbi/RMariaDB/issues/201),
  [@dirkschumacher](https://github.com/dirkschumacher)).

### Internal

- Remove BH dependency by inlining the header files
  ([\#208](https://github.com/r-dbi/RMariaDB/issues/208)).

## RMariaDB 1.1.0 (2021-01-05)

### Features

- [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) now
  supports a `timezone_out` argument. Explicitly setting `timezone` to
  `NULL` tries to detect the database time zone
  ([\#116](https://github.com/r-dbi/RMariaDB/issues/116)).
- `BIT(1)` columns are returned as `logical`
  ([\#84](https://github.com/r-dbi/RMariaDB/issues/84)).
- [`dbQuoteLiteral()`](https://dbi.r-dbi.org/reference/dbQuoteLiteral.html)
  now correctly quotes difftime values
  ([\#188](https://github.com/r-dbi/RMariaDB/issues/188)).

### Bug fixes

- Timestamp values are now written correctly if the database connection
  uses a time zone other than UTC. Deviations still might occur at DST
  boundaries, therefore it is still safer to use UTC as the database
  connection ([\#116](https://github.com/r-dbi/RMariaDB/issues/116)).
- Timestamp roundtrip no longer fails on Windows i386
  ([\#117](https://github.com/r-dbi/RMariaDB/issues/117)).
- [`dbBind()`](https://dbi.r-dbi.org/reference/dbBind.html) also works
  for `"Date"` values that are stored as integers
  ([\#187](https://github.com/r-dbi/RMariaDB/issues/187)).

## RMariaDB 1.0.11 (2020-12-16)

### Features

- Windows: update to libmariadbclient 3.1.11
- Add `timezone` argument to
  [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html)
  ([\#184](https://github.com/r-dbi/RMariaDB/issues/184),
  [@ycphs](https://github.com/ycphs)).
- [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  and [`dbBind()`](https://dbi.r-dbi.org/reference/dbBind.html)
  correctly interpret difftime values with units other than `"secs"`.

### Internal

- `./configure` no longer requires `bash`
  ([@jeroen](https://github.com/jeroen)).
- Switch to GitHub Actions
  ([\#185](https://github.com/r-dbi/RMariaDB/issues/185), thanks
  [@ankane](https://github.com/ankane)).

## RMariaDB 1.0.10 (2020-08-26)

### Features

- [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html) gains
  a `timeout` argument, defaults to 10. Use `Inf` or a negative value
  for no timeout
  ([\#169](https://github.com/r-dbi/RMariaDB/issues/169)).
- Support fractional seconds in datetime values for reading and writing
  ([\#157](https://github.com/r-dbi/RMariaDB/issues/157)).

### Bug fixes

- [`dbDataType()`](https://rmariadb.r-dbi.org/dev/reference/dbDataType.md)
  returns `VARCHAR(1)` for length-0 character vectors.
- [`dbDataType()`](https://rmariadb.r-dbi.org/dev/reference/dbDataType.md)
  returns `VARCHAR()` for factors.
- [`dbSendQuery()`](https://dbi.r-dbi.org/reference/dbSendQuery.html)
  and
  [`dbSendStatement()`](https://dbi.r-dbi.org/reference/dbSendStatement.html)
  clear the result set if
  [`dbBind()`](https://dbi.r-dbi.org/reference/dbBind.html) throws an
  error.
- Check that input to
  [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  is a data frame
  ([\#160](https://github.com/r-dbi/RMariaDB/issues/160),
  [@rossholmberg](https://github.com/rossholmberg)).

## RMariaDB 1.0.9 (2020-07-03)

- Use `VARCHAR` as data type for string columns
  ([\#159](https://github.com/r-dbi/RMariaDB/issues/159)).
- Encode column names as UTF-8
  ([\#109](https://github.com/r-dbi/RMariaDB/issues/109)).

## RMariaDB 1.0.8 (2019-12-17)

- Implement
  [`dbGetInfo()`](https://dbi.r-dbi.org/reference/dbGetInfo.html)
  according to the specification.
- Include information about `libssl-dev` in `configure` and
  `DESCRIPTION` ([\#101](https://github.com/r-dbi/RMariaDB/issues/101)).

## RMariaDB 1.0.7 (2019-12-02)

- Get rid of `auto_ptr`, which causes `R CMD check` warnings on R-devel.

## RMariaDB 1.0.6 (2018-05-05)

- Add support for `bigint` argument to
  [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html),
  supported values are `"integer64"`, `"integer"`, `"numeric"` and
  `"character"`. Large integers are returned as values of that type
  (r-dbi/DBItest#133).
- Data frames resulting from a query always have unique non-empty column
  names (r-dbi/DBItest#137).
- New arguments `temporary` and `fail_if_missing` (default: `TRUE`) to
  [`dbRemoveTable()`](https://dbi.r-dbi.org/reference/dbRemoveTable.html)
  (r-dbi/DBI#141, r-dbi/DBI#197).
- Using
  [`dbCreateTable()`](https://dbi.r-dbi.org/reference/dbCreateTable.html)
  and
  [`dbAppendTable()`](https://dbi.r-dbi.org/reference/dbAppendTable.html)
  internally (r-dbi/DBI#74).
- Implement [`format()`](https://rdrr.io/r/base/format.html) method for
  `MariaDBConnection` (r-dbi/DBI#163).
- Reexporting [`Id()`](https://dbi.r-dbi.org/reference/Id.html),
  [`DBI::dbIsReadOnly()`](https://dbi.r-dbi.org/reference/dbIsReadOnly.html)
  and
  [`DBI::dbCanConnect()`](https://dbi.r-dbi.org/reference/dbCanConnect.html).
- Now imports DBI 1.0.0.

## RMariaDB 1.0.5 (2018-04-02)

- [`dbGetException()`](https://dbi.r-dbi.org/reference/dbGetException.html)
  is no longer reexported from DBI.
- `NaN` and `Inf` are converted to `NULL` when writing to the database
  ([\#77](https://github.com/r-dbi/RMariaDB/issues/77)).
- Values of class `"integer64"` are now supported for
  [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  and [`dbBind()`](https://dbi.r-dbi.org/reference/dbBind.html)
  ([\#87](https://github.com/r-dbi/RMariaDB/issues/87)).
- Schema support, as specified by DBI:
  [`dbListObjects()`](https://dbi.r-dbi.org/reference/dbListObjects.html),
  [`dbUnquoteIdentifier()`](https://dbi.r-dbi.org/reference/dbUnquoteIdentifier.html)
  and [`Id()`](https://dbi.r-dbi.org/reference/Id.html).
- Names in the `x` argument to
  [`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html)
  are preserved in the output (r-lib/DBI#173).
- Replace non-portable `timegm()` with private implementation
  ([\#78](https://github.com/r-dbi/RMariaDB/issues/78)).
- Update libmariadbclient to version 2.3.5 on Windows
  ([\#92](https://github.com/r-dbi/RMariaDB/issues/92),
  [@jeroen](https://github.com/jeroen)).

## RMariaDB 1.0-4 (2017-12-11)

- Attempt to fix Solaris builds by redefining `timegm` symbol if the
  macro `sun` is defined.
- Fix examples running on CRAN by using only temporary tables and
  `overwrite = TRUE`.
- Refactor connection and result handling to be more similar to other
  backends.
- Add support for R 3.1, but DBI \>= 0.5 is required
  ([\#68](https://github.com/r-dbi/RMariaDB/issues/68)).
- Queries that bypass the prepared statement framework (like
  `SHOW PLUGINS`) return data
  ([\#70](https://github.com/r-dbi/RMariaDB/issues/70),
  [@nbenn](https://github.com/nbenn)).
- A temporary table can be created via
  [`dbWriteTable()`](https://dbi.r-dbi.org/reference/dbWriteTable.html)
  if a table by the same name exists. If a temporary table of the same
  name exists, the error will be raised by the database itself, because
  this condition cannot be checked beforehand.

## RMariaDB 1.0-2 (2017-10-01)

Initial release, compliant to the DBI specification.

- Test almost all test cases of the DBI specification.
- Fully support parametrized queries
  ([\#22](https://github.com/r-dbi/RMariaDB/issues/22),
  [\#27](https://github.com/r-dbi/RMariaDB/issues/27),
  [\#39](https://github.com/r-dbi/RMariaDB/issues/39)).
- Queries not supported by the prepared statement protocol still can be
  run via
  [`dbExecute()`](https://dbi.r-dbi.org/reference/dbExecute.html) or
  [`dbSendStatement()`](https://dbi.r-dbi.org/reference/dbSendStatement.html),
  the function `mariadbExecQuery()` has been removed
  ([\#28](https://github.com/r-dbi/RMariaDB/issues/28)).
- Spec-compliant transactions
  ([\#38](https://github.com/r-dbi/RMariaDB/issues/38),
  [\#49](https://github.com/r-dbi/RMariaDB/issues/49)).
- 64-bit integers are now supported through the `bit64` package.
  Unfortunately, this also means that numeric literals (as in
  `SELECT 1`) are returned as 64-bit integers
  ([\#12](https://github.com/r-dbi/RMariaDB/issues/12)).
- Correct handling of DATETIME and TIME columns
  ([\#52](https://github.com/r-dbi/RMariaDB/issues/52),
  [@noahwilliamsson](https://github.com/noahwilliamsson)). Support
  timestamp values with sub-second precision on output, and with year
  beyond 2038 ([\#56](https://github.com/r-dbi/RMariaDB/issues/56)).
- The connection now uses the “utf8mb4” charset by default
  ([\#7](https://github.com/r-dbi/RMariaDB/issues/7)).
- New default `row.names = FALSE`.
- New SSL-related arguments to
  [`dbConnect()`](https://dbi.r-dbi.org/reference/dbConnect.html):
  `ssl.key`, `ssl.cert`, `ssl.ca`, `ssl.capath`, `ssl.cipher`
  ([\#131](https://github.com/r-dbi/RMariaDB/issues/131),
  [\#148](https://github.com/r-dbi/RMariaDB/issues/148),
  [@adamchainz](https://github.com/adamchainz)).
- CI for Linux, Windows, and OS X
  ([\#25](https://github.com/r-dbi/RMariaDB/issues/25)).
- Support for Connector/C from both MariaDB and MySQL.

## RMariaDB 0.11-1 (2016-03-24)

- RMariaDB fully supports DATE and DATETIME columns. On output, DATE
  columns will be converted to vectors of `Date`s and DATETIME will be
  converted to `POSIXct`. To faciliate correct computation of time zone,
  RMariaDB always sets the session timezone to UTC.

- RMariaDB has been rewritten (essentially from scratch) in C++ with
  Rcpp. This has considerably reduced the amount of code, and allow us
  to take advantage of the more sophisticated memory management tools
  available in Rcpp. This rewrite should yield some minor performance
  improvements, but most importantly protect against memory leaks and
  crashes. It also provides a better base for future development.

- Support for prepared queries: create prepared query with
  [`dbSendQuery()`](https://dbi.r-dbi.org/reference/dbSendQuery.html)
  and bind values with
  [`dbBind()`](https://dbi.r-dbi.org/reference/dbBind.html).
  [`dbSendQuery()`](https://dbi.r-dbi.org/reference/dbSendQuery.html)
  and [`dbGetQuery()`](https://dbi.r-dbi.org/reference/dbGetQuery.html)
  also support inline parameterised queries, like
  `dbGetQuery(mariadbDefault(), "SELECT * FROM mtcars WHERE cyl = :cyl", params = list(cyl = 4))`.
  This has no performance benefits but protects you from SQL injection
  attacks.

- [`dbListFields()`](https://dbi.r-dbi.org/reference/dbListFields.html)
  has been removed. Please use
  [`dbColumnInfo()`](https://dbi.r-dbi.org/reference/dbColumnInfo.html)
  instead.

- [`dbGetInfo()`](https://dbi.r-dbi.org/reference/dbGetInfo.html) has
  been removed. Please use the individual metadata functions.

- Information formerly contain in
  [`summary()`](https://rdrr.io/r/base/summary.html) methods has now
  been integrated into [`show()`](https://rdrr.io/r/methods/show.html)
  methods.

- [`make.db.names()`](https://dbi.r-dbi.org/reference/make.db.names.html)
  has been deprecated. Use
  [`dbQuoteIdentifier()`](https://dbi.r-dbi.org/reference/dbQuoteIdentifier.html)
  instead.

- `isIdCurrent()` has been deprecated. Use
  [`dbIsValid()`](https://dbi.r-dbi.org/reference/dbIsValid.html)
  instead.

- `dbApply()`, `dbMoreResults()` and `dbNextResults()` have been
  removed. These were always flagged as experimental, and now the
  experiment is over.

- `dbEscapeStrings()` has been deprecated. Please use `dbQuoteStrings()`
  instead.

- dbObjectId compatibility shim removed

- Add SSL support on Windows.

- Fix repetition of strings in subsequent rows
  ([@peternowee](https://github.com/peternowee),
  [\#125](https://github.com/r-dbi/RMariaDB/issues/125)).

- Always set connection character set to utf-8

- Backport build system improvements from stable branch

- Reenable Travis-CI, switch to R Travis, collect coverage
