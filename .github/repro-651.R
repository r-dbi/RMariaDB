# Reproducer for https://github.com/r-dbi/RMariaDB/issues/651, run by
# .github/workflows/repro-651.yaml.
# Drop this file together with the workflow before any fix merges.
#
# Runs the scenario of the "#621" test in tests/testthat/test-dbDisconnect.R
# in a loop: SIGINT during a fetch, then a query ("send") or dbDisconnect()
# ("disconnect") from the interrupt handler.
# After each iteration, it checks with a new connection whether the server is
# still there, and whether it restarted (Uptime going down).
#
# Usage: Rscript repro-651.R <send|disconnect> <iterations> <verdict file>

args <- commandArgs(trailingOnly = TRUE)
action <- args[[1]]
n_iter <- as.integer(args[[2]])
verdict_file <- args[[3]]

suppressPackageStartupMessages({
  library(DBI)
  library(RMariaDB)
})

stopifnot(action %in% c("send", "disconnect"))

digits <- "(SELECT 0 AS x UNION ALL SELECT 1 UNION ALL SELECT 2 UNION ALL SELECT 3 UNION ALL SELECT 4 UNION ALL SELECT 5 UNION ALL SELECT 6 UNION ALL SELECT 7 UNION ALL SELECT 8 UNION ALL SELECT 9)"
sql <- paste0(
  "SELECT a.x + 10 * b.x + 100 * c.x + 1000 * d.x AS n FROM ",
  paste0(digits, " ", letters[1:4], collapse = ", ")
)

# REPRO_HOST etc. override the [rs-dbi] group of ~/.my.cnf,
# to vary the transport (TCP to 127.0.0.1 or the Unix socket via localhost)
connect_args <- Filter(nzchar, list(
  host = Sys.getenv("REPRO_HOST"),
  user = Sys.getenv("REPRO_USER"),
  password = Sys.getenv("REPRO_PASSWORD")
))
connect <- function() do.call(dbConnect, c(list(MariaDB(), dbname = "test"), connect_args))

server_procs <- function() {
  out <- suppressWarnings(system(
    "ps -axo pid,ppid,etime,command | grep -E '[m]ariadbd|[m]ysqld'",
    intern = TRUE
  ))
  if (length(out) == 0) "<none>" else out
}

# Returns NULL if no connection can be made
server_status <- function() {
  tryCatch(
    {
      con <- connect()
      on.exit(dbDisconnect(con))
      st <- dbGetQuery(
        con,
        "SHOW GLOBAL STATUS WHERE Variable_name IN ('Uptime', 'Threads_connected', 'Aborted_clients', 'Aborted_connects')"
      )
      stats::setNames(as.numeric(st$Value), st$Variable_name)
    },
    error = function(e) structure(NA, msg = conditionMessage(e))
  )
}

write_verdict <- function(verdict) {
  cat(verdict, "\n", sep = "")
  writeLines(verdict, verdict_file)
}

con0 <- connect()
print(dbGetQuery(
  con0,
  "SELECT VERSION() AS version, @@log_error AS log_error, @@datadir AS datadir, @@pid_file AS pid_file, @@log_warnings AS log_warnings"
))
# More detail in the error log about aborted connections
tryCatch(
  dbExecute(con0, "SET GLOBAL log_warnings = 4"),
  error = function(e) message("SET GLOBAL log_warnings failed: ", conditionMessage(e))
)
dbDisconnect(con0)
print(dbGetInfo(MariaDB()))
cat("Server processes before:\n")
writeLines(server_procs())

prev <- server_status()
print(prev)

hits <- 0L
crashes <- integer()
for (i in seq_len(n_iter)) {
  conn <- connect()
  rs <- dbSendQuery(conn, sql)
  handled <- 0L
  msg <- tryCatch(
    withCallingHandlers(
      {
        tools::pskill(Sys.getpid(), tools::SIGINT)
        RMariaDB:::result_fetch(rs@ptr, -1L)
        "no error"
      },
      interrupt = function(c) {
        handled <<- handled + 1L
        suppressWarnings(
          if (action == "send") {
            dbClearResult(dbSendQuery(conn, "SELECT 1"))
          } else {
            dbDisconnect(conn)
          }
        )
        invokeRestart("resume")
      }
    ),
    error = conditionMessage
  )
  hit <- grepl("while it was being fetched", msg)
  hits <- hits + hit

  followup <- ""
  if (hit && action == "send") {
    followup <- tryCatch(
      paste0("followup=", dbGetQuery(conn, "SELECT 1 AS a")$a),
      error = function(e) paste0("followup error: ", conditionMessage(e))
    )
  }
  if (dbIsValid(conn)) suppressWarnings(dbDisconnect(conn))

  st <- server_status()
  cat(sprintf(
    "[%s %02d] hit=%s handled=%d msg=%s %s | %s\n",
    action, i, hit, handled, substr(gsub("\n", " ", msg), 1, 80), followup,
    if (anyNA(st)) paste("NO SERVER:", attr(st, "msg")) else paste(names(st), st, sep = "=", collapse = " ")
  ))

  restarted <- anyNA(st) || (!anyNA(prev) && st[["Uptime"]] < prev[["Uptime"]])
  if (restarted) {
    crashes <- c(crashes, i)
    cat("SERVER_GONE at iteration ", i, "\n", sep = "")
    writeLines(server_procs())
    # Wait for mysqld_safe to restart the server, then go on counting
    for (wait in 1:30) {
      st <- server_status()
      if (!anyNA(st)) break
      Sys.sleep(1)
    }
    if (anyNA(st)) {
      cat("Server not back after 30 s: ", attr(st, "msg"), "\n", sep = "")
      break
    }
  }
  prev <- st
}

verdict <- if (length(crashes) == 0) {
  sprintf("OK (%d iterations, %d hits)", i, hits)
} else {
  sprintf(
    "SERVER_GONE %d times in %d iterations (%d hits), first at iteration %d",
    length(crashes), i, hits, crashes[[1]]
  )
}
cat("Server processes after:\n")
writeLines(server_procs())
write_verdict(verdict)
