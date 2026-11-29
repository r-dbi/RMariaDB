#include "pch.h"
#include "DeferredWarnings.h"

static std::vector<std::string> deferred_warnings;
static std::vector<std::string> pending_warnings;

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

void defer_pending_warning(const std::string& msg) {
  pending_warnings.push_back(msg);
}

void raise_pending_warnings() {
  std::vector<std::string> warnings;
  warnings.swap(pending_warnings);

  for (const auto& msg : warnings) {
    cpp11::warning("%s", msg.c_str());
  }
}
