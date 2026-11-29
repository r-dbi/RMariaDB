#include "pch.h"
#include "DeferredWarnings.h"

static std::vector<std::string> deferred_warnings;
static std::vector<std::string> toplevel_warnings;

void defer_warning(const std::string& msg) {
  deferred_warnings.push_back(msg);
}

void clear_deferred_warnings() {
  deferred_warnings.clear();
}

void raise_deferred_warnings() {
  // Take ownership first, so that the queue is empty
  // even if a warning is turned into an error.
  std::vector<std::string> warnings;
  warnings.swap(deferred_warnings);

  for (const auto& msg : warnings) {
    cpp11::warning("%s", msg.c_str());
  }
}

void defer_toplevel_warning(const std::string& msg) {
  toplevel_warnings.push_back(msg);
}

// Returns and clears the warnings queued by destructors,
// R code signals them.
[[cpp11::register]]
cpp11::strings take_toplevel_warnings() {
  std::vector<std::string> warnings;
  warnings.swap(toplevel_warnings);

  cpp11::writable::strings out(static_cast<R_xlen_t>(warnings.size()));
  for (size_t i = 0; i < warnings.size(); ++i) {
    out[static_cast<R_xlen_t>(i)] = warnings[i];
  }
  return out;
}
