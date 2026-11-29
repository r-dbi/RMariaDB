#ifndef __RMARIADB_MY_UTILS__
#define __RMARIADB_MY_UTILS__

// Generic data frame utils ----------------------------------------------------

// Set up S3 classes correctly
void df_s3(
  const cpp11::list& df,
  const std::vector<MariaFieldType>& types,
  MariaBigint bigint
);

// A data frame with names, class and row names, and columns still NULL
cpp11::writable::list df_create_empty(
  const std::vector<std::string>& names,
  int n
);

cpp11::list df_create(
  const std::vector<MariaFieldType>& types,
  const std::vector<std::string>& names,
  int n,
  MariaBigint bigint = BIGINT_INTEGER64
);

int days_from_civil(int y, int m, int d);

#endif
