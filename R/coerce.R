sql_data <- function(value, conn, row.names = FALSE, warn = FALSE) {
  row.names <- compatRowNames(row.names)
  value <- sqlRownamesToColumn(value, row.names)

  value <- factor_to_string(value, warn = warn)
  value <- string_to_utf8(value)
  value <- difftime_to_hms(value)
  value <- posixlt_to_posixct(value, conn@timezone)
  value <- time_to_finite(value)
  value <- numeric_to_finite(value)
  value <- date_to_double(value)
  value
}

factor_to_string <- function(value, warn = FALSE) {
  is_factor <- vlapply(value, is.factor)
  if (warn && any(is_factor)) {
    warning("Factors converted to character", call. = FALSE)
  }
  value[is_factor] <- lapply(value[is_factor], as.character)
  value
}

quote_string <- function(value, conn) {
  is_character <- vlapply(value, is.character)
  value[is_character] <- lapply(value[is_character], dbQuoteString, conn = conn)
  value
}

string_to_utf8 <- function(value) {
  is_char <- vlapply(value, is.character)
  value[is_char] <- lapply(value[is_char], enc2utf8)
  value
}

difftime_to_hms <- function(value) {
  is_difftime <- vlapply(value, inherits, "difftime")
  # https://github.com/tidyverse/hms/issues/84
  value[is_difftime] <- lapply(value[is_difftime], function(x) {
    mode(x) <- "double"
    hms::as_hms(x)
  })
  value
}

posixlt_to_posixct <- function(value, timezone) {
  is_posixlt <- vlapply(value, inherits, "POSIXt")
  value[is_posixlt] <- lapply(value[is_posixlt], function(x) {
    x <- as.POSIXct(x)

    # The database expects times as local time
    if (timezone != "UTC") {
      x <- lubridate::with_tz(x, timezone)
      x <- lubridate::force_tz(x, "UTC")
    }

    x
  })
  value
}

# Infinite values are an error,
# NaN is missing like NA and becomes NULL.
numeric_to_finite <- function(value) {
  is_numeric <- vlapply(value, is.numeric) & !vlapply(value, is.integer)
  n_infinite <- integer(length(value))
  for (i in which(is_numeric)) {
    x <- value[[i]]
    n_infinite[[i]] <- sum(is.infinite(x))
    x[!is.finite(x)] <- NA
    value[[i]] <- x
  }
  if (any(n_infinite > 0)) {
    stopc(
      "Can't represent ", sum(n_infinite), " infinite numeric value(s) in column(s) ",
      column_labels(value, which(n_infinite > 0)),
      ": use `NA` for missing values."
    )
  }
  value
}

# The binding counts microseconds in a 64-bit integer,
# so larger values cannot be represented (#613).
# Infinite values and finite values beyond the range are an error,
# missing values become NULL.
max_time_seconds <- 9.2e12

time_to_finite <- function(value) {
  is_time <- vlapply(value, inherits, c("POSIXct", "POSIXlt", "difftime", "Date"))
  n_infinite <- integer(length(value))
  n_out_of_range <- integer(length(value))
  for (i in which(is_time)) {
    x <- value[[i]]
    if (inherits(x, "POSIXlt")) {
      x <- as.POSIXct(x)
    }
    seconds <- if (inherits(x, "Date")) {
      as.numeric(x) * 86400
    } else if (inherits(x, "difftime")) {
      as.numeric(x, units = "secs")
    } else {
      as.numeric(x)
    }
    n_infinite[[i]] <- sum(is.infinite(seconds))
    n_out_of_range[[i]] <- sum(is.finite(seconds) & abs(seconds) > max_time_seconds)
    x[!is.finite(x)] <- NA
    value[[i]] <- x
  }
  if (any(n_infinite > 0)) {
    stopc(
      "Can't represent ", sum(n_infinite), " infinite time value(s) in column(s) ",
      column_labels(value, which(n_infinite > 0)),
      ": use `NA` for missing values."
    )
  }
  if (any(n_out_of_range > 0)) {
    stopc(
      "Can't represent ", sum(n_out_of_range), " time value(s) in column(s) ",
      column_labels(value, which(n_out_of_range > 0)),
      ": the absolute value must not exceed ", format(max_time_seconds), " seconds."
    )
  }
  value
}

# Backticked names of the columns or parameters at positions `bad`,
# or `#<position>` for those without a name.
column_labels <- function(value, bad) {
  labels <- names(value)[bad]
  if (is.null(labels)) {
    labels <- rep("", length(bad))
  }
  labels <- ifelse(
    !is.na(labels) & nzchar(labels),
    paste0("`", labels, "`"),
    paste0("#", bad)
  )
  paste(labels, collapse = ", ")
}

date_to_double <- function(value) {
  is_date <- vlapply(value, inherits, "Date")
  value[is_date] <- lapply(value[is_date], function(x) {
    mode(x) <- "double"
    x
  })
  value
}
