# TJpgDec

ChaN, TJpgDec R0.03 (2021). Redistribution terms are at the top of
[tjpgd.c](tjpgd.c). Base files [tjpgd.c and tjpgd.h from Espressif](https://github.com/espressif/idf-extra-components/tree/fa162edcd3549c022dc460be69a55fff25c70840/esp_jpeg/tjpgd)
(Git blob IDs `804f0ecf129c8eb11f40e3185ac5c8b27bc6d4ed` and
`8181b080a7cd4ad6cf5f804b6216abfff6a682d2`).

AirPaper supplies a local configuration and a stricter single-scan baseline
profile. Changes include exact SOI, segment/table/scan validation, exposing
the skipped marker ID to read APP1, bounding transform arithmetic, and
separating the RGB workspace from the MCU buffer. The wrapper checks EOI
and end-of-file using the unread bytes left in the non-lookahead decoder.
