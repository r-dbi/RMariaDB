.onLoad <- function(libname, pkgname) {
  driver_init()
  # Registered by name: positions shift when other packages add or remove callbacks
  suppressWarnings(removeTaskCallback(toplevel_callback_name))
  addTaskCallback(raise_toplevel_warnings, name = toplevel_callback_name)
}

.onUnload <- function(libname, pkgname) {
  raise_toplevel_warnings()
  suppressWarnings(removeTaskCallback(toplevel_callback_name))
  driver_done()
}

toplevel_callback_name <- "RMariaDB_toplevel_warnings"

# Signals the warnings that destructors queued during garbage collection,
# such as for a connection that was never disconnected.
# Runs as a task callback after each top-level call,
# instead of in whichever unrelated call happened to trigger the collection.
# An error, e.g. with options(warn = 2), is printed and does not stop the loop,
# so that the callback stays registered.
raise_toplevel_warnings <- function(...) {
  for (msg in take_toplevel_warnings()) {
    try(warning(msg, call. = FALSE))
  }
  TRUE
}
