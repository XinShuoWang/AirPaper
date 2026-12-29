#pragma once
/* AirPaper: RGB888, block downscaling and strict entropy decoding.
 * FASTDECODE=0 avoids speculative reads/padding past the end of the scan.
 * Prefix public symbols to avoid ESP32 ROM/SDK decoder name collisions. */
#define JD_SZBUF 1024
#define JD_FORMAT 0
#define JD_USE_SCALE 1
#define JD_TBLCLIP 0
#define JD_FASTDECODE 0
#define JD_DEFAULT_HUFFMAN 0
#define jd_prepare airpaper_jd_prepare
#define jd_decomp airpaper_jd_decomp
