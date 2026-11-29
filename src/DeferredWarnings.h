#ifndef __RMARIADB_DEFERRED_WARNINGS__
#define __RMARIADB_DEFERRED_WARNINGS__

#include <string>

// Warnings raised while C++ code holds a result or a connection
// are queued here instead of being signaled right away.
// Signaling a warning runs R calling handlers,
// which may clear the result or close the connection under our feet (#601).
// The entry points in result.cpp and connection.cpp signal the queued warnings
// after the C++ work is done, just before returning to R.
void defer_warning(const std::string& msg);

// Drops the warnings left by an earlier call that failed before signaling.
// Call at the start of each entry point that signals deferred warnings,
// so that they never surface in an unrelated later call.
void clear_deferred_warnings();

// Signals and clears all warnings queued by the current call.
// Call only when no C++ object state is touched afterwards:
// a calling handler may free it, and with options(warn = 2)
// the first warning becomes an error that unwinds the caller.
void raise_deferred_warnings();

// Warnings from destructors that run during garbage collection
// belong to no particular call.
// They are queued as pending and signaled at the start of the next call
// into the library, see raise_pending_warnings().
// Destructors only queue: they must never call into R.
void defer_pending_warning(const std::string& msg);

// Signals and clears the pending warnings.
// Call at the start of an entry point, before any C++ work,
// so that a warning turned into an error leaves no state changed.
void raise_pending_warnings();

#endif
