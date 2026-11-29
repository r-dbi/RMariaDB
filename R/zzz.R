.onLoad <- function(libname, pkgname) {
  driver_init();
  # A wrapper object, see altrep_register_wrapper_()
  x <- numeric(64)
  wrapper <- x
  attr(wrapper, "a") <- 1
  altrep_register_wrapper_(x, wrapper)
}

.onUnload <- function(libname, pkgname) {
  driver_done();
}
