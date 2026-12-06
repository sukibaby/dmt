# NAME

dmt - Debian Mirror Tester

# SYNOPSIS

**dmt** \[*OPTIONS*\]

# DESCRIPTION

Measure the download speed and latency of various Debian mirrors.
**dmt** provides an easy way to determine which mirrors are most optimal
for your connection. It reads the Debian official mirror list to build a
set of valid servers, and filters them based on user-provided options if
necessary. After testing, it will show a ranking of the fastest mirrors
based on time to start transfer, as well as a ranking of the fastest
mirrors based on download speed. By default, 5 results are shown.

# OPTIONS

**--country *CODES***  
Filter mirrors by ISO 3166-1 alpha-2 country code (e.g., US, GB, FR).
Separate multiple country codes with commas (e.g., US,CA). Only tests
mirrors located in the specified country or countries.

**--no-official-mirrors**  
Exclude debian.org mirrors from testing. Tests only community mirrors.

**--only-official-mirrors**  
Test only official debian.org mirrors. Ignores community mirrors. Can be
combined with **--country** to test official mirrors in the specified
country or countries.

**--count *NUMBER***  
Number of top results to display for latency and speed rankings. Default
is 5 results. To disable this option (display all results), provide a
very large number.

**--timeout *MILLISECONDS***  
Set the timeout for individual mirror requests, in milliseconds. Default
is 60 seconds (60000 ms). To disable this option (wait indefinitely for
a response), provide a very large number.

**--help**  
Display the help message and exit.

# EXAMPLES

Test all mirrors and show top 5 fastest:

> dmt

Test only mirrors in France:

> dmt --country FR

Test only official Debian mirrors in Germany:

> dmt --only-official-mirrors --country DE

Test community mirrors and show top 10 results:

> dmt --no-official-mirrors --count 10

Test with a custom timeout of 5 seconds:

> dmt --timeout 5000

# AUTHOR

sukibaby (https://github.com/sukibaby)

# SEE ALSO

https://github.com/sukibaby/dmt

# COPYRIGHT

This project, dmt, is licensed under the MIT license. dmt uses libcurl
(https://curl.se/libcurl/).
