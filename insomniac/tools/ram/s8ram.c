// RAM test for the Galaxy S8 / S8+ (Exynos 8895) with the Insomniac kernel.
//   s8ram compare <rounds> 1794 2002 2080	speed of the CPU's and the GPU's memory
//   s8ram check <MHz> <seconds>		writes and checks data, CPU and GPU at once
// Build: aarch64-linux-android28-clang -O2 -o s8ram s8ram.c -lEGL -lGLESv3
// s8_ram.sh runs it. The steps take turns in "compare", so heat and other apps hit each of them the
// same way. The step is set with max_freq of the RAM. The big cores stay at 1937 MHz,
// the GPU at its highest allowed clock. At the end everything is as it was before.
#define _GNU_SOURCE
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define MB (1024UL * 1024)
#define SPD (24 * MB)
#define CHN (48 * MB)
#define BUF (48 * MB)			/* GPU */
#define ITEMS (BUF / 64)		/* one work item moves 64 bytes */
#define NT 8
#define TOP 2080000
#define BIG 1937000
#define SEC 0.2
#define MAXS 6
#define MAXR 20
#define MIF "/sys/class/devfreq/17000010.devfreq_mif/"
#define MALI "/sys/devices/platform/13900000.mali/"
#define CPU4 "/sys/devices/system/cpu/cpu4/cpufreq/scaling_cur_freq"

enum { READ, WRITE, COPY, DELAY, GREAD, GWRITE, GCOPY };
static const struct { const char *name; int op, first, last; } tests[] = {
	{ "CPU read, 8 cores", READ, 0, 7 },
	{ "CPU write, 8 cores", WRITE, 0, 7 },
	{ "CPU copy, 8 cores", COPY, 0, 7 },
	{ "CPU read, 4 big", READ, 4, 7 },
	{ "CPU write, 4 big", WRITE, 4, 7 },
	{ "CPU copy, 4 big", COPY, 4, 7 },
	{ "CPU delay, ns", DELAY, 5, 5 },
	{ "GPU read", GREAD, 0, 0 },
	{ "GPU write", GWRITE, 0, 0 },
	{ "GPU copy", GCOPY, 0, 0 },
};
#define TESTS (int)(sizeof(tests) / sizeof(tests[0]))

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec * 1e-9;
}

/************************ files ************************/
static const char *path(const char *p)
{
	static char b[4][256];
	static int n;
	const char *r = getenv("S8_ROOT");

	n = (n + 1) & 3;
	snprintf(b[n], 256, "%s%s", r ? r : "", p);
	return b[n];
}
static int put(const char *p, const char *text)
{
	int fd = open(path(p), O_WRONLY | O_TRUNC), ok;

	if (fd < 0)
		return -1;
	ok = write(fd, text, strlen(text)) == (ssize_t)strlen(text);
	close(fd);
	return ok ? 0 : -1;
}
static int get(const char *p, char *b, size_t size)
{
	int fd = open(path(p), O_RDONLY), r = fd < 0 ? -1 : read(fd, b, size - 1);

	if (fd >= 0)
		close(fd);
	b[r > 0 ? r : 0] = 0;
	return r;
}
static long num(const char *p)
{
	char b[64];

	return get(p, b, sizeof(b)) > 0 ? atol(b) : -1;
}
/* the number behind a name in a file with several lines */
static int temp(const char *p, const char *name)
{
	char b[1200], *q;

	if (get(p, b, sizeof(b)) <= 0 || !(q = strstr(b, name)))
		return 0;
	return atoi(q + strlen(name));
}
static int bus, cmin, cmax;
static void hold(int fd, int v) { if (write(fd, &v, 4) != 4) puts("hold failed"); }
static char ram_max[32], gpu_max[32], gpu_min[32];

static struct { long ram, big, gpu; int cpu_temp, gpu_temp; } seen[MAXS];
static int cur;
/* called while a test runs: what the clocks really are, and the heat */
static void look(int gpu)
{
	long v;
	int t;

	v = num(MIF "cur_freq");
	if (!seen[cur].ram || v < seen[cur].ram)
		seen[cur].ram = v;
	if (gpu) {
		v = num(MALI "clock");
		if (v > 0 && (!seen[cur].gpu || v < seen[cur].gpu))
			seen[cur].gpu = v;
		t = num("/sys/kernel/gpu/gpu_tmu");
		if (t > seen[cur].gpu_temp)
			seen[cur].gpu_temp = t;
	} else {
		v = num(CPU4);
		if (v > 0 && (!seen[cur].big || v < seen[cur].big))
			seen[cur].big = v;
		t = temp("/sys/power/cpu_dvfs_max_temp", "[cpu_temp]");
		if (t > seen[cur].cpu_temp)
			seen[cur].cpu_temp = t;
	}
}
static int set(int mhz)
{
	char b[16];

	snprintf(b, sizeof(b), "%d", mhz * 1000);
	if (put(MIF "max_freq", b) || num(MIF "max_freq") != mhz * 1000L)
		return -1;
	hold(cmax, BIG);
	hold(cmin, BIG);
	hold(bus, TOP);			/* the maximum above cuts it */
	put(MALI "min_clock", gpu_max);
	usleep(100000);
	return 0;
}
static void finish(void)
{
	hold(bus, 0);
	hold(cmin, 0);
	put(MIF "max_freq", ram_max);
	put(MALI "min_clock", gpu_min);
}
static void quit(int sig)
{
	finish();
	_exit(128 + sig);
}

/************************ CPU ************************/
static char *src[NT], *dst[NT];
static uint32_t *chain;
static volatile int go, stop;
static struct { uint64_t n; char pad[120]; } done[NT];
static int op;

static void pin(int cpu)
{
	cpu_set_t s;
	CPU_ZERO(&s);
	CPU_SET(cpu, &s);
	sched_setaffinity(0, sizeof(s), &s);
}
#ifdef __aarch64__
static void rd(const char *p, size_t n)
{
	const char *e = p + n;
	__asm__ volatile(
		"1: ldp q0,q1,[%0]\n ldp q2,q3,[%0,#32]\n"
		"prfm pldl1strm,[%0,#512]\n"
		"add %0,%0,#64\n cmp %0,%1\n b.lo 1b\n"
		: "+r"(p) : "r"(e) : "v0", "v1", "v2", "v3", "cc", "memory");
}
static void wr(char *p, size_t n)
{
	char *e = p + n;
	__asm__ volatile(
		"movi v0.16b,#0x5a\n"
		"1: stp q0,q0,[%0]\n stp q0,q0,[%0,#32]\n"
		"add %0,%0,#64\n cmp %0,%1\n b.lo 1b\n"
		: "+r"(p) : "r"(e) : "v0", "cc", "memory");
}
static void cp(char *d, const char *s, size_t n)
{
	const char *e = s + n;
	__asm__ volatile(
		"1: ldp q0,q1,[%0]\n ldp q2,q3,[%0,#32]\n"
		"prfm pldl1strm,[%0,#512]\n"
		"stp q0,q1,[%1]\n stp q2,q3,[%1,#32]\n"
		"add %0,%0,#64\n add %1,%1,#64\n cmp %0,%2\n b.lo 1b\n"
		: "+r"(s), "+r"(d) : "r"(e)
		: "v0", "v1", "v2", "v3", "cc", "memory");
}
#else	/* only to try the program on a PC */
static void rd(const char *p, size_t n) { static volatile uint64_t x; uint64_t s = 0; for (size_t i = 0; i < n / 8; i++) s += ((const uint64_t *)p)[i]; x = s; }
static void wr(char *p, size_t n) { memset(p, 0x5a, n); }
static void cp(char *d, const char *s, size_t n) { memcpy(d, s, n); }
#endif
static void *worker(void *a)
{
	long id = (long)a;
	uint64_t n = 0;

	pin(id);
	while (!go)
		;
	while (!stop)
		for (size_t o = 0; o < SPD && !stop; o += MB / 4) {
			if (op == READ)
				rd(src[id] + o, MB / 4);
			else if (op == WRITE)
				wr(dst[id] + o, MB / 4);
			else
				cp(dst[id] + o, src[id] + o, MB / 4);
			n += MB / 4;
		}
	done[id].n = n;
	return 0;
}
static double bandwidth(int t)
{
	pthread_t th[NT];
	uint64_t s = 0;
	double a, b;

	op = tests[t].op;
	go = stop = 0;
	for (long i = tests[t].first; i <= tests[t].last; i++)
		pthread_create(&th[i], 0, worker, (void *)i);
	usleep(20000);
	a = now();
	go = 1;
	usleep(SEC * 5e5);
	look(0);
	usleep(SEC * 5e5);
	stop = 1;
	b = now();
	for (int i = tests[t].first; i <= tests[t].last; i++)
		pthread_join(th[i], 0), s += done[i].n;
	/* a copy counts what it copies, as rambw does */
	return s / (b - a) / 1e9;
}
static void *delay(void *a)
{
	uint32_t p = 0;
	long n = 0;
	double t0, t1;

	pin(5);
	t0 = now();
	do {
		for (int i = 0; i < 20000; i++)
			p = chain[p * 16UL];
		n += 20000;
		t1 = now();
	} while (t1 - t0 < 0.15);
	__asm__ volatile("" : : "r"(p));
	*(double *)a = (t1 - t0) / n * 1e9;
	return 0;
}

/************************ GPU ************************/
enum { FILL = 3, CHECK, PROGS };
static const char *body[PROGS] = {
	"uvec4 v=a[i]^a[i+1u]^a[i+2u]^a[i+3u]; if(v==uvec4(k)) c[0]=1u;",
	"uvec4 v=uvec4(i,k,i,k); b[i]=v; b[i+1u]=v; b[i+2u]=v; b[i+3u]=v;",
	"b[i]=a[i]; b[i+1u]=a[i+1u]; b[i+2u]=a[i+2u]; b[i+3u]=a[i+3u];",
	"for(uint n=i;n<i+4u;n++) b[n]=f(n);",
	"for(uint n=i;n<i+4u;n++){ uvec4 x=a[n]^f(n);"
		"if(x!=uvec4(0)){ atomicAdd(c[1],1u); atomicOr(c[2],x.x|x.y|x.z|x.w); } }",
};
static GLuint prog[PROGS], uk[PROGS], gsrc, gdst, cnt;

static int fail(const char *what, int code)
{
	printf("  GPU: %s (%x)\n", what, code);
	return -1;
}
static int gl_start(void)
{
	static const EGLint ca[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, 0x40, EGL_NONE };
	static const EGLint pa[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
	static const EGLint xa[] = { 0x3098, 3, 0x30FB, 1, EGL_NONE };
	static const char *head =
		"#version 310 es\nprecision highp float; precision highp int;\n"
		"layout(local_size_x=128) in; uniform uint k;\n"
		"layout(std430,binding=0) readonly buffer A{uvec4 a[];};\n"
		"layout(std430,binding=1) writeonly buffer B{uvec4 b[];};\n"
		"layout(std430,binding=2) buffer C{uint c[];};\n"
		/* k makes every round's data different */
		"uvec4 f(uint n){ uvec4 x=uvec4(n+k)*uvec4(0x9e3779b1u,0x85ebca77u,0xc2b2ae3du,0x27d4eb2fu); return x^(x>>15); }\n"
		"void main(){ uint i=gl_GlobalInvocationID.x*4u; %s }\n";
	EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	EGLConfig c;
	EGLContext x;
	EGLSurface s;
	EGLint n = 0;
	GLuint *bufs[] = { &gsrc, &gdst, &cnt };
	char text[2400], log[200];

	if (d == EGL_NO_DISPLAY || !eglInitialize(d, 0, 0))
		return fail("no display", eglGetError());
	eglBindAPI(EGL_OPENGL_ES_API);
	if (!eglChooseConfig(d, ca, &c, 1, &n) || n < 1)
		return fail("no configuration", eglGetError());
	s = eglCreatePbufferSurface(d, c, pa);
	x = eglCreateContext(d, c, EGL_NO_CONTEXT, xa);
	if (x == EGL_NO_CONTEXT || !eglMakeCurrent(d, s, s, x))
		return fail("no OpenGL ES 3.1", eglGetError());
	for (int i = 0; i < PROGS; i++) {
		GLuint sh = glCreateShader(GL_COMPUTE_SHADER);
		const char *t = text;
		GLint ok;

		snprintf(text, sizeof(text), head, body[i]);
		glShaderSource(sh, 1, &t, 0);
		glCompileShader(sh);
		prog[i] = glCreateProgram();
		glAttachShader(prog[i], sh);
		glLinkProgram(prog[i]);
		glGetProgramiv(prog[i], GL_LINK_STATUS, &ok);
		if (!ok) {
			glGetShaderInfoLog(sh, sizeof(log), 0, log);
			return printf("  %s\n", log), fail("program", i);
		}
		uk[i] = glGetUniformLocation(prog[i], "k");
	}
	for (int i = 0; i < 3; i++) {
		glGenBuffers(1, bufs[i]);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, *bufs[i]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, i < 2 ? BUF : 16, 0, GL_DYNAMIC_COPY);
	}
	n = glGetError();
	return n ? fail("no memory", n) : 0;
}
/* runs one program over the whole buffer n times, returns seconds, < 0: hung */
static double work(int k, int n, GLuint a, GLuint b, unsigned int seed)
{
	GLsync f;
	GLenum r = GL_TIMEOUT_EXPIRED;
	double t0;

	glFinish();
	glUseProgram(prog[k]);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, a);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, b);
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, cnt);
	glUniform1ui(uk[k], seed);
	t0 = now();
	for (int i = 0; i < n; i++) {
		glDispatchCompute(ITEMS / 128, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	}
	f = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
	glFlush();
	if (n > 4)
		look(1);
	for (int i = 0; i < 100 && r == GL_TIMEOUT_EXPIRED; i++)
		r = glClientWaitSync(f, GL_SYNC_FLUSH_COMMANDS_BIT, 100000000);
	glDeleteSync(f);
	if (r != GL_ALREADY_SIGNALED && r != GL_CONDITION_SATISFIED)
		return -1;
	return now() - t0;
}
static int loops[3];
static double gpu_speed(int k)
{
	double t = work(k, loops[k], gsrc, gdst, 12345);

	/* like the CPU's: a copy counts once */
	return t <= 0 ? -1 : (double)BUF * loops[k] / t / 1e9;
}
static uint32_t gbits;
/* number of wrong 16 byte pieces, -1: hung */
static long wrong(GLuint what, unsigned int seed)
{
	static const uint32_t zero[4];
	uint32_t *p, r;

	glBindBuffer(GL_SHADER_STORAGE_BUFFER, cnt);
	glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, 16, zero);
	if (work(CHECK, 1, what, gdst == what ? gsrc : gdst, seed) < 0)
		return -1;
	glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, cnt);
	p = glMapBufferRange(GL_SHADER_STORAGE_BUFFER, 0, 16, GL_MAP_READ_BIT);
	if (!p)
		return -1;
	r = p[1];
	gbits |= p[2];
	glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
	return r;
}
/* writes, copies and checks both buffers once */
static long gpu_check(unsigned int seed)
{
	long a, b;

	if (work(FILL, 1, gdst, gsrc, seed) < 0 || work(GCOPY - GREAD, 1, gsrc, gdst, seed) < 0)
		return -1;
	a = wrong(gsrc, seed);
	b = wrong(gdst, seed);
	return a < 0 || b < 0 ? -1 : a + b;
}

/************************ data check ************************/
static uint64_t bad, moved;
static double until;
static uint64_t cbits;
/* what belongs at word i in pass p: random bits, or all wires flipping at once */
static inline uint64_t want(uint64_t i, uint64_t p)
{
	uint64_t x;

	switch (p & 3) {
	case 1:
		return (i & 1) ? ~0ULL : 0;
	case 3:
		return (i & 1) ? 0xAAAA5555AAAA5555ULL : 0x5555AAAA5555AAAAULL;
	default:
		x = (i + 1) * 0x9E3779B97F4A7C15ULL ^ p * 0xD1B54A32D192ED03ULL;
		return x ^ x >> 29;
	}
}
static void *checker(void *a)
{
	long id = (long)a;
	uint64_t *s = (uint64_t *)src[id], *d = (uint64_t *)dst[id], n = 0, m = 0, bits = 0, p = id * 7, x;

	pin(id);
	do {
		for (size_t i = 0; i < SPD / 8; i++)
			s[i] = want(i, p);
		cp(dst[id], src[id], SPD);
		for (size_t i = 0; i < SPD / 8; i++) {
			x = d[i] ^ want(i, p);
			n += !!x;
			bits |= x;
		}
		for (size_t i = 0; i < SPD / 8; i++) {
			x = s[i] ^ want(i, p);
			n += !!x;
			bits |= x;
		}
		m += 5 * SPD;
		p++;
	} while (now() < until);
	__atomic_fetch_add(&bad, n, __ATOMIC_RELAXED);
	__atomic_fetch_or(&cbits, bits, __ATOMIC_RELAXED);
	__atomic_fetch_add(&moved, m, __ATOMIC_RELAXED);
	return 0;
}
/* CPU and GPU at once, returns wrong pieces or -1 */
static long both(double sec, uint64_t *bytes)
{
	pthread_t th[NT];
	unsigned int seed = 1;
	long g = 0, w;

	bad = moved = 0;
	until = now() + sec;
	for (long i = 0; i < NT; i++)
		pthread_create(&th[i], 0, checker, (void *)i);
	do {
		w = gpu_check(seed += 77777);
		g += w > 0 ? w : 0;
		*bytes += 5 * BUF;
		look(0);
		look(1);
	} while (w >= 0 && now() < until);
	for (int i = 0; i < NT; i++)
		pthread_join(th[i], 0);
	*bytes += moved;
	return w < 0 ? -1 : g + (long)bad;
}

static int cmp(const void *a, const void *b)
{
	double x = *(const double *)a, y = *(const double *)b;
	return x < y ? -1 : x > y;
}
static double median(const double *v, int n)
{
	double s[MAXR];
	memcpy(s, v, n * sizeof(*s));
	qsort(s, n, sizeof(*s), cmp);
	return (s[(n - 1) / 2] + s[n / 2]) / 2;
}
static int prepare(void)
{
	uint32_t n = CHN / 64, *perm = malloc(n * 4UL);

	for (int i = 0; i < NT; i++) {
		src[i] = mmap(0, SPD, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		dst[i] = mmap(0, SPD, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (src[i] == MAP_FAILED || dst[i] == MAP_FAILED)
			return -1;
		memset(src[i], 1, SPD);
		memset(dst[i], 1, SPD);
	}
	chain = mmap(0, CHN, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (chain == MAP_FAILED || !perm)
		return -1;
	for (uint32_t i = 0; i < n; i++)
		perm[i] = i;
	srand(1);
	for (uint32_t i = n - 1; i > 0; i--) {
		uint32_t j = (((uint32_t)rand() << 8) ^ rand()) % i, t = perm[i];
		perm[i] = perm[j];
		perm[j] = t;
	}
	for (uint32_t i = 0; i < n; i++)
		chain[perm[i] * 16UL] = perm[(i + 1) % n];
	free(perm);
	return 0;
}

static void clocks(int i)
{
	printf("RAM %ld, big cores %ld, GPU %ld MHz, CPU %d C, GPU %d C", seen[i].ram / 1000,
	       seen[i].big / 1000, seen[i].gpu / 1000, seen[i].cpu_temp, seen[i].gpu_temp);
}

int main(int argc, char **argv)
{
	static double v[MAXS][TESTS][MAXR];
	static long wr_data[MAXS];
	int check = argc == 4 && !strcmp(argv[1], "check");
	int rounds = argc > 2 ? atoi(argv[2]) : 0, ns = argc - 3, slow = 0;
	uint64_t bytes = 0;

	setvbuf(stdout, 0, _IOLBF, 0);
	if (!check && (argc < 4 || strcmp(argv[1], "compare") || ns > MAXS || rounds < 1 || rounds > MAXR))
		return puts("s8ram compare <rounds> <MHz> <MHz> ... | s8ram check <MHz> <seconds>"), 1;

	bus = open(path("/dev/bus_throughput"), O_RDWR);
	cmin = open(path("/dev/cluster1_freq_min"), O_RDWR);
	cmax = open(path("/dev/cluster1_freq_max"), O_RDWR);
	if (bus < 0 || cmin < 0 || cmax < 0 || get(MALI "max_clock", gpu_max, sizeof(gpu_max)) <= 0 ||
	    get(MALI "min_clock", gpu_min, sizeof(gpu_min)) <= 0 || get(MIF "max_freq", ram_max, sizeof(ram_max)) <= 0)
		return puts("Can't hold the clocks, this needs root and the Insomniac kernel."), 1;
	if (prepare())
		return puts("Not enough free memory"), 1;
	if (gl_start())
		return 1;
	signal(SIGINT, quit);
	signal(SIGTERM, quit);
	signal(SIGHUP, quit);
	signal(SIGPIPE, quit);

	if (check) {
		long w;

		if (set(atoi(argv[2])))
			return finish(), printf("  The kernel refused %s MHz.\n", argv[2]), 1;
		w = both(atoi(argv[3]), &bytes);
		finish();
		printf("  ");
		clocks(0);
		if (w < 0)
			return puts("\n  the GPU hung"), 2;
		printf("\n  %.0f GB checked, %ld wrong", bytes / 1e9, w);
		if (w)
			printf(" (bits: CPU %016llx, GPU %08x)", (unsigned long long)cbits, gbits);
		puts("");
		if (!w && seen[0].ram != atol(argv[2]) * 1000)
			return puts("  The RAM did not stay at this step, so this says nothing about it."), 3;
		return w ? 2 : 0;
	}

	if (set(atoi(argv[3])))
		return finish(), printf("  The kernel refused %s MHz.\n", argv[3]), 1;
	/* as many runs as fit in a fifth of a second */
	for (int k = 0; k < 3; k++) {
		double t;

		work(k, 2, gsrc, gdst, 1);
		t = work(k, 4, gsrc, gdst, 1);
		if (t <= 0)
			return finish(), fail("no answer", k), 1;
		loops[k] = t < 0.004 ? 200 : SEC / (t / 4) + 1;
	}
	for (int r = 0; r < rounds; r++)
		for (int j = 0; j < ns; j++) {
			int s = (r + j) % ns;		/* takes turns at going first */
			long w;

			cur = s;
			if (set(atoi(argv[3 + s])))
				return finish(), printf("  The kernel refused %s MHz.\n", argv[3 + s]), 1;
			for (int t = 0; t < TESTS; t++) {
				pthread_t th;

				if (tests[t].op == DELAY) {
					pthread_create(&th, 0, delay, &v[s][t][r]);
					pthread_join(th, 0);
				} else if (tests[t].op >= GREAD) {
					v[s][t][r] = gpu_speed(tests[t].op - GREAD);
				} else {
					v[s][t][r] = bandwidth(t);
				}
				if (v[s][t][r] < 0)
					return finish(), fail("no answer", t), 1;
			}
			w = both(0, &bytes);
			if (w < 0)
				return finish(), fail("no answer", CHECK), 1;
			wr_data[s] += w;
			fputc('.', stderr);
		}
	finish();
	fputc('\n', stderr);

	for (int s = 0; s < ns; s++) {
		printf("[%s] lowest seen: ", argv[3 + s]);
		clocks(s);
		printf(", wrong data: %ld\n", wr_data[s]);
		slow |= seen[s].ram != atol(argv[3 + s]) * 1000;
	}
	if (slow)
		puts("The RAM did not stay at its step all the time, see above.");
	printf("\n%-20s", "GB/s");
	for (int s = 0; s < ns; s++)
		printf(s ? "          %4s   " : "     %4s", argv[3 + s]);
	puts("");
	for (int t = 0; t < TESTS; t++) {
		printf("%-20s", tests[t].name);
		for (int s = 0; s < ns; s++) {
			double d[MAXR];

			for (int r = 0; r < rounds; r++)
				d[r] = (v[s][t][r] / v[0][t][r] - 1) * 100;
			printf("%9.2f", median(v[s][t], rounds));
			if (s)
				printf(" %+6.1f%%", median(d, rounds));
		}
		puts("");
	}
	return 0;
}
