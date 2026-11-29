#ifndef RMARIADB_MARIA_ALTREP_H
#define RMARIADB_MARIA_ALTREP_H

#include "MariaChunk.h"

// Builds the data frame for a fetched chunk.
// Atomic columns are ALTREP vectors that read from the chunk on access
// and share ownership of it;
// list columns (binary data) are built eagerly.
cpp11::list df_from_chunk(const MariaChunkPtr& chunk);

#endif  // RMARIADB_MARIA_ALTREP_H
