/*
 * libredwood-gputest.dylib: a standalone OSmesa OpenGL ES 3 draw/readback test,
 * loaded into backboardd by libredwood-sb12.dylib when boot-arg gltest=1 is set.
 * It proves Mesa/freedreno on the kernel's RedwoodGPU can submit and finish a draw
 * without depending on CoreAnimation's EAGL bridge.
 *
 * Runs entirely in the constructor: creates an off-screen ES3 context, renders a
 * green triangle over a red clear into an RGBA texture FBO, reads two pixels back
 * and logs `gputest: PASS` or `gputest: FAIL`.
 */
#include <stddef.h>
#include <stdint.h>

typedef unsigned long size_t;
extern long write(int, const void *, size_t);

typedef struct osmesa_context *OSMesaContext;
extern OSMesaContext OSMesaCreateContextAttribs(const int *attributes, OSMesaContext share);
extern unsigned char OSMesaMakeCurrent(OSMesaContext context, void *buffer, unsigned type, int width, int height);
extern void OSMesaDestroyContext(OSMesaContext context);

typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef unsigned char GLboolean, GLubyte;
typedef char GLchar;
typedef float GLfloat;
typedef long GLintptr, GLsizeiptr;

extern const GLubyte *glGetString(GLenum name);
extern GLenum glGetError(void);
extern void glViewport(GLint x, GLint y, GLsizei w, GLsizei h);
extern void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
extern void glClear(GLbitfield mask);
extern void glFlush(void);
extern void glFinish(void);
extern void glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void *data);
extern void glGenTextures(GLsizei n, GLuint *textures);
extern void glBindTexture(GLenum target, GLuint texture);
extern void glTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei w, GLsizei h, GLint border,
    GLenum format, GLenum type, const void *data);
extern void glTexParameteri(GLenum target, GLenum pname, GLint param);
extern void glGenFramebuffers(GLsizei n, GLuint *framebuffers);
extern void glBindFramebuffer(GLenum target, GLuint framebuffer);
extern void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
extern GLenum glCheckFramebufferStatus(GLenum target);
extern GLuint glCreateShader(GLenum type);
extern void glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length);
extern void glCompileShader(GLuint shader);
extern void glGetShaderiv(GLuint shader, GLenum pname, GLint *params);
extern void glGetShaderInfoLog(GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
extern void glDeleteShader(GLuint shader);
extern GLuint glCreateProgram(void);
extern void glAttachShader(GLuint program, GLuint shader);
extern void glBindAttribLocation(GLuint program, GLuint index, const GLchar *name);
extern void glLinkProgram(GLuint program);
extern void glGetProgramiv(GLuint program, GLenum pname, GLint *params);
extern void glGetProgramInfoLog(GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog);
extern void glUseProgram(GLuint program);
extern void glDeleteProgram(GLuint program);
extern void glGenVertexArrays(GLsizei n, GLuint *arrays);
extern void glBindVertexArray(GLuint array);
extern void glGenBuffers(GLsizei n, GLuint *buffers);
extern void glBindBuffer(GLenum target, GLuint buffer);
extern void glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
extern void glEnableVertexAttribArray(GLuint index);
extern void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride,
    const void *pointer);
extern void glDrawArrays(GLenum mode, GLint first, GLsizei count);

#define OSMESA_RGBA             0x1908
#define OSMESA_FORMAT           0x22
#define OSMESA_DEPTH_BITS       0x30
#define OSMESA_STENCIL_BITS     0x31
#define OSMESA_PROFILE          0x33
#define OSMESA_CONTEXT_MAJOR_VERSION 0x36
#define OSMESA_CONTEXT_MINOR_VERSION 0x37
#define OSMESA_ES_PROFILE       0x38

#define GL_UNSIGNED_BYTE        0x1401
#define GL_FLOAT                0x1406
#define GL_TRIANGLES            0x0004
#define GL_COLOR_BUFFER_BIT     0x00004000
#define GL_TEXTURE_2D           0x0de1
#define GL_RGBA                 0x1908
#define GL_RGBA8                0x8058
#define GL_TEXTURE_MIN_FILTER   0x2801
#define GL_TEXTURE_MAG_FILTER   0x2802
#define GL_NEAREST              0x2600
#define GL_FRAMEBUFFER          0x8d40
#define GL_COLOR_ATTACHMENT0    0x8ce0
#define GL_FRAMEBUFFER_COMPLETE 0x8cd5
#define GL_VERTEX_SHADER        0x8b31
#define GL_FRAGMENT_SHADER      0x8b30
#define GL_COMPILE_STATUS       0x8b81
#define GL_LINK_STATUS          0x8b82
#define GL_INFO_LOG_LENGTH      0x8b84
#define GL_ARRAY_BUFFER         0x8892
#define GL_STATIC_DRAW          0x88e4
#define GL_VENDOR               0x1f00
#define GL_RENDERER             0x1f01
#define GL_VERSION              0x1f02

static void
say(const char *s)
{
	size_t n = 0;

	while (s[n]) {
		n++;
	}
	write(2, s, n);
}

static size_t
str_len(const char *s)
{
	size_t n = 0;

	while (s[n]) {
		n++;
	}
	return n;
}

static int
str_has(const char *s, const char *n)
{
	if (s == NULL || n == NULL) {
		return 0;
	}
	for (; *s; s++) {
		const char *a = s, *b = n;

		while (*b && *a == *b) {
			a++;
			b++;
		}
		if (!*b) {
			return 1;
		}
	}
	return 0;
}

static void
say_value(const char *label, long v)
{
	char buf[128];
	size_t n = 0;
	char digits[24];
	int k = 0;
	unsigned long u;

	while (label[n] && n < 96) {
		buf[n] = label[n];
		n++;
	}
	if (v < 0) {
		buf[n++] = '-';
		u = (unsigned long)(-(v + 1)) + 1;
	} else {
		u = (unsigned long)v;
	}
	do {
		digits[k++] = (char)('0' + (u % 10));
		u /= 10;
	} while (u != 0);
	while (k) {
		buf[n++] = digits[--k];
	}
	buf[n++] = '\n';
	write(2, buf, n);
}

static void
say_hex(const char *label, unsigned long v)
{
	char buf[128];
	size_t n = 0;

	while (label[n] && n < 96) {
		buf[n] = label[n];
		n++;
	}
	for (int i = 28; i >= 0; i -= 4) {
		buf[n++] = "0123456789abcdef"[(v >> i) & 15];
	}
	buf[n++] = '\n';
	write(2, buf, n);
}

static void
say_string(const char *label, const char *s)
{
	char buf[256];
	size_t n = 0;

	while (label[n] && n < 64) {
		buf[n] = label[n];
		n++;
	}
	if (s != NULL) {
		size_t l = str_len(s);

		if (l > sizeof(buf) - n - 2) {
			l = sizeof(buf) - n - 2;
		}
		for (size_t i = 0; i < l; i++) {
			buf[n++] = s[i];
		}
	}
	buf[n++] = '\n';
	write(2, buf, n);
}

static void
say_log(const char *label, const char *log)
{
	if (log == NULL || log[0] == 0) {
		return;
	}
	say(label);
	say(log);
	if (log[str_len(log) - 1] != '\n') {
		say("\n");
	}
}

static const char vertex_source[] =
    "#version 300 es\n"
    "in vec2 pos;\n"
    "void main() { gl_Position = vec4(pos, 0.0, 1.0); }\n";

static const char fragment_source[] =
    "#version 300 es\n"
    "precision mediump float;\n"
    "out vec4 colour;\n"
    "void main() { colour = vec4(0.0, 1.0, 0.0, 1.0); }\n";

__attribute__((constructor)) static void
gputest_run(void)
{
	static const int attributes[] = {
		OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_STENCIL_BITS, 8,
		OSMESA_PROFILE, OSMESA_ES_PROFILE,
		OSMESA_CONTEXT_MAJOR_VERSION, 3, OSMESA_CONTEXT_MINOR_VERSION, 0,
		0
	};
	unsigned char window[64 * 64 * 4];
	unsigned char pixels[64 * 64 * 4];
	unsigned char centre[4] = { 0, 0, 0, 0 }, corner_a[4] = { 0, 0, 0, 0 }, corner_b[4] = { 0, 0, 0, 0 };
	const GLfloat vertices[] = { -0.5f, -0.5f, 0.5f, -0.5f, 0.0f, 0.5f };
	const GLchar *vs = vertex_source, *fs = fragment_source;
	GLuint tex = 0, fbo = 0, vao = 0, vbo = 0, vsh = 0, fsh = 0, prog = 0;
	GLint ok = 0, loglen = 0;
	GLenum status, error;
	const char *renderer, *version, *vendor;
	OSMesaContext ctx;
	int passed = 1;

	say("gputest: start (OSMesa ES3 draw/readback)\n");
	ctx = OSMesaCreateContextAttribs(attributes, NULL);
	if (ctx == NULL) {
		say("gputest: FAIL no ES3 OSMesa context\n");
		return;
	}
	for (size_t i = 0; i < sizeof(window); i++) {
		window[i] = 0;
	}
	if (!OSMesaMakeCurrent(ctx, window, GL_UNSIGNED_BYTE, 64, 64)) {
		say("gputest: FAIL OSMesaMakeCurrent\n");
		OSMesaDestroyContext(ctx);
		return;
	}
	renderer = (const char *)glGetString(GL_RENDERER);
	version = (const char *)glGetString(GL_VERSION);
	vendor = (const char *)glGetString(GL_VENDOR);
	say_string("gputest: renderer ", renderer);
	say_string("gputest: version ", version);
	say_string("gputest: vendor ", vendor);
	if (renderer == NULL || str_has(renderer, "softpipe") || str_has(renderer, "llvmpipe")) {
		say("gputest: NOTE software renderer (RedwoodGPU not used)\n");
		passed = 0;
	}

	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	for (size_t i = 0; i < sizeof(pixels); i++) {
		pixels[i] = 0;
	}
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	say_hex("gputest: fbo status 0x", status);
	if (status != GL_FRAMEBUFFER_COMPLETE) {
		passed = 0;
	}

	glViewport(0, 0, 64, 64);
	glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	vsh = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vsh, 1, &vs, NULL);
	glCompileShader(vsh);
	glGetShaderiv(vsh, GL_COMPILE_STATUS, &ok);
	say_value("gputest: vertex compile status ", ok);
	if (!ok) {
		passed = 0;
		glGetShaderiv(vsh, GL_INFO_LOG_LENGTH, &loglen);
		if (loglen > 1 && loglen < 512) {
			char log[512];

			log[0] = 0;
			glGetShaderInfoLog(vsh, sizeof(log), NULL, log);
			say_log("gputest: vertex log: ", log);
		}
	}
	fsh = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fsh, 1, &fs, NULL);
	glCompileShader(fsh);
	glGetShaderiv(fsh, GL_COMPILE_STATUS, &ok);
	say_value("gputest: fragment compile status ", ok);
	if (!ok) {
		passed = 0;
		glGetShaderiv(fsh, GL_INFO_LOG_LENGTH, &loglen);
		if (loglen > 1 && loglen < 512) {
			char log[512];

			log[0] = 0;
			glGetShaderInfoLog(fsh, sizeof(log), NULL, log);
			say_log("gputest: fragment log: ", log);
		}
	}
	prog = glCreateProgram();
	glAttachShader(prog, vsh);
	glAttachShader(prog, fsh);
	glBindAttribLocation(prog, 0, "pos");
	glLinkProgram(prog);
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	say_value("gputest: program link status ", ok);
	if (!ok) {
		passed = 0;
		glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &loglen);
		if (loglen > 1 && loglen < 512) {
			char log[512];

			log[0] = 0;
			glGetProgramInfoLog(prog, sizeof(log), NULL, log);
			say_log("gputest: program log: ", log);
		}
	}

	glGenVertexArrays(1, &vao);
	glBindVertexArray(vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, NULL);
	glUseProgram(prog);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glFlush();
	glFinish();

	glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, centre);
	glReadPixels(2, 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corner_a);
	glReadPixels(2, 61, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, corner_b);
	error = glGetError();
	say_value("gputest: centre R ", centre[0]);
	say_value("gputest: centre G ", centre[1]);
	say_value("gputest: centre B ", centre[2]);
	say_value("gputest: centre A ", centre[3]);
	say_value("gputest: corner-bottom R ", corner_a[0]);
	say_value("gputest: corner-bottom G ", corner_a[1]);
	say_value("gputest: corner-top R ", corner_b[0]);
	say_value("gputest: corner-top G ", corner_b[1]);
	say_hex("gputest: glGetError 0x", error);
	if (!(centre[1] > 200 && centre[0] < 50 && centre[2] < 50 && centre[3] > 200) ||
	    !(corner_a[0] > 200 && corner_a[1] < 50 && corner_a[2] < 50 && corner_a[3] > 200) ||
	    !(corner_b[0] > 200 && corner_b[1] < 50 && corner_b[2] < 50 && corner_b[3] > 200)) {
		passed = 0;
	}
	say(passed ? "gputest: PASS (GPU ES3 draw and readback)\n" : "gputest: FAIL\n");

	if (prog != 0) {
		glDeleteProgram(prog);
	}
	if (vsh != 0) {
		glDeleteShader(vsh);
	}
	if (fsh != 0) {
		glDeleteShader(fsh);
	}
	OSMesaMakeCurrent(NULL, NULL, 0, 0, 0);
	OSMesaDestroyContext(ctx);
}
