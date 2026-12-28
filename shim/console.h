#pragma once
#include <stdint.h>

#define FB_BASE		0x90001000UL	/* SLA: ABL MDP SSPP source (splash_region + 0x1000) */
#define FB_W		720
#define FB_H		1280
/* The continuous-splash buffer is 24bpp packed RGB888 (DT: mdss-dsi-bpp=0x18),
 * 720*3 = 2160-byte stride. sysfs fb0 reports 32bpp/2944 for the kernel's
 * separate framebuffer, which is not the one under the shim. */
#define FB_STRIDE	(FB_W * 3)

#define BLACK	0xff000000U
#define RED	0xffff0000U
#define BLUE	0xff0000a0U
#define WHITE	0xffffffffU
#define YELLOW	0xffffff00U
#define GREEN	0xff00ff00U

extern volatile uint8_t *con_fb;

void con_clear(uint32_t bg);
void con_diag_bars(void);
void con_skip(void);
void con_str(const char *label, const char *s);
void con_hex(const char *label, uint64_t v);
/* label, then "a=xxxxxxxx b=xxxxxxxx" style pairs of 32-bit values */
void con_hex2(const char *label, const char *a, uint32_t va, const char *b, uint32_t vb);
