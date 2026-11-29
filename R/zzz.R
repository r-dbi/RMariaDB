.onLoad <- function(libname, pkgname) {
  driver_init()
  toplevel_callback$id <- addTaskCallback(
    raise_toplevel_warnings,
    name = "RMariaDB_toplevel_warnings"
  )
}

.onUnload <- function(libname, pkgname) {
  if (!is.null(toplevel_callback$id)) {
    removeTaskCallback(toplevel_callback$id)
    toplevel_callback$id <- NULL
  }
  driver_done()
}

toplevel_callback <- new.env(parent = emptyenv())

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
