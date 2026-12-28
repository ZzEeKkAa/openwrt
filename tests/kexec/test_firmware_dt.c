/*
 * Tests how kexec completes a device tree file from the running one.
 * Run by test_firmware_dt.sh with the patched source of kexec-tools.
 *
 * With three file names it completes a real device tree instead:
 * test_firmware_dt RUNNING.dtb NEW.dtb OUTPUT.dtb
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libfdt.h>
#include "firmware-dt.h"

#define SIZE 65536

static int failed;

#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("FAIL %s:%d: %s\n", __func__, __LINE__, #condition); \
		failed = 1; \
	} \
} while (0)

struct tree {
	uint32_t address_cells;
	const char *memory;	/* node name, NULL for none */
	uint32_t reg[8];
	int reg_cells;
	int version;		/* -1 for none */
};

static const struct tree router = {
	2, "memory", { 0, 0x40000000, 0, 0xa300000, 0, 0x54f00000, 0, 0x6b100000 }, 8, 2
};

/* U-Boot writes the version in the byte order of the CPU */
static void version_bytes(unsigned char *out, int version)
{
	memset(out, 0, 4);
	out[0] = version;
}

static char *build(const struct tree *t)
{
	char *fdt = calloc(1, SIZE);
	unsigned char bytes[4];
	uint32_t reg[8];
	int i, bad = 0;

	bad |= fdt_create(fdt, SIZE);
	bad |= fdt_finish_reservemap(fdt);
	bad |= fdt_begin_node(fdt, "");
	bad |= fdt_property_cell(fdt, "#address-cells", t->address_cells);
	bad |= fdt_property_cell(fdt, "#size-cells", 2);
	if (t->version >= 0) {
		version_bytes(bytes, t->version);
		bad |= fdt_property(fdt, "soc_version_major", bytes, 4);
	}
	if (t->memory) {
		for (i = 0; i < t->reg_cells; i++)
			reg[i] = cpu_to_fdt32(t->reg[i]);
		bad |= fdt_begin_node(fdt, t->memory);
		bad |= fdt_property_string(fdt, "device_type", "memory");
		bad |= fdt_property(fdt, "reg", reg, 4 * t->reg_cells);
		bad |= fdt_end_node(fdt);
	}
	/* Like ours, without a kaslr-seed */
	bad |= fdt_begin_node(fdt, "chosen");
	bad |= fdt_property_string(fdt, "stdout-path", "serial0");
	bad |= fdt_end_node(fdt);
	bad |= fdt_end_node(fdt);
	bad |= fdt_finish(fdt);
	if (bad) {
		printf("FAIL cannot build a test tree\n");
		exit(1);
	}
	return fdt;
}

static int has_reg(const void *fdt, const char *path, const struct tree *t)
{
	int len, i, node = fdt_path_offset(fdt, path);
	const uint32_t *reg = node < 0 ? NULL : fdt_getprop(fdt, node, "reg", &len);

	if (!reg || len != 4 * t->reg_cells)
		return 0;
	for (i = 0; i < t->reg_cells; i++)
		if (fdt32_to_cpu(reg[i]) != t->reg[i])
			return 0;
	return 1;
}

static int has_version(const void *fdt, int version)
{
	unsigned char bytes[4];
	int len;
	const void *value = fdt_getprop(fdt, 0, "soc_version_major", &len);

	version_bytes(bytes, version);
	return value && len == 4 && !memcmp(value, bytes, 4);
}

static int complete(const struct tree *running, const struct tree *new, char **fdt)
{
	char *from = build(running);
	off_t size;
	int ret;

	*fdt = build(new);
	size = fdt_totalsize(*fdt);
	ret = firmware_dt_complete(from, fdt, &size);
	if (!ret) {
		CHECK(size == (off_t)fdt_totalsize(*fdt));
		CHECK(!fdt_check_header(*fdt));
		CHECK(fdt_path_offset(*fdt, "/chosen") > 0);
	}
	free(from);
	return ret;
}

static void test_adds_what_is_missing(void)
{
	struct tree new = { 2, NULL, { 0 }, 0, -1 };
	char *fdt;

	CHECK(complete(&router, &new, &fdt) == 0);
	CHECK(has_reg(fdt, "/memory", &router));
	CHECK(has_version(fdt, 2));
	CHECK(!fdt_getprop(fdt, 0, "soc_version_minor", NULL));
	free(fdt);
}

static void test_keeps_what_is_there(void)
{
	struct tree new = { 2, "memory", { 0, 0x40000000, 0, 0x1000000 }, 4, 1 };
	char *fdt;

	CHECK(complete(&router, &new, &fdt) == 0);
	CHECK(has_reg(fdt, "/memory", &new));
	CHECK(has_version(fdt, 1));
	free(fdt);
}

static void test_fills_an_empty_memory_node(void)
{
	struct tree new = { 2, "memory", { 0, 0x40000000, 0, 0 }, 4, -1 };
	char *fdt;

	CHECK(complete(&router, &new, &fdt) == 0);
	CHECK(has_reg(fdt, "/memory", &router));
	free(fdt);
}

static void test_fills_an_empty_memory_node_with_an_address(void)
{
	struct tree new = { 2, "memory@40000000", { 0, 0x40000000, 0, 0 }, 4, -1 };
	char *fdt;

	CHECK(complete(&router, &new, &fdt) == 0);
	CHECK(has_reg(fdt, "/memory", &router));
	free(fdt);
}

static void test_rejects_other_address_sizes(void)
{
	struct tree new = { 1, NULL, { 0 }, 0, -1 };
	char *fdt;

	CHECK(complete(&router, &new, &fdt) == -FDT_ERR_BADSTRUCTURE);
	CHECK(fdt_path_offset(fdt, "/memory") < 0);
	free(fdt);
}

static void test_rejects_a_damaged_file(void)
{
	char *from = build(&router), *fdt = calloc(1, 64), *before = fdt;
	off_t size = 64;

	CHECK(firmware_dt_complete(from, &fdt, &size) < 0);
	CHECK(fdt == before && size == 64);
	free(from);
	free(fdt);
}

static void test_rejects_a_truncated_file(void)
{
	char *from = build(&router), *whole = build(&router), *fdt;
	off_t size = fdt_totalsize(whole) - 8;

	/* Exactly this large, so that the sanitizer notices any read beyond */
	fdt = malloc(size);
	memcpy(fdt, whole, size);
	CHECK(firmware_dt_complete(from, &fdt, &size) == -FDT_ERR_TRUNCATED);
	free(from);
	free(whole);
	free(fdt);
}

static char *load(const char *name, off_t *size)
{
	char *buf = calloc(1, 1 << 20);
	FILE *f = fopen(name, "rb");

	*size = f ? fread(buf, 1, 1 << 20, f) : 0;
	if (!*size) {
		perror(name);
		exit(1);
	}
	fclose(f);
	return buf;
}

int main(int argc, char **argv)
{
	if (argc == 4) {
		off_t running_size, size;
		char *running = load(argv[1], &running_size);
		char *fdt = load(argv[2], &size);
		FILE *f;
		int ret = firmware_dt_complete(running, &fdt, &size);

		f = ret ? NULL : fopen(argv[3], "wb");
		if (!f || fwrite(fdt, 1, size, f) != (size_t)size || fclose(f)) {
			printf("FAIL %s: %d\n", argv[2], ret);
			return 1;
		}
		free(running);
		free(fdt);
		return 0;
	}
	test_adds_what_is_missing();
	test_keeps_what_is_there();
	test_fills_an_empty_memory_node();
	test_fills_an_empty_memory_node_with_an_address();
	test_rejects_other_address_sizes();
	test_rejects_a_damaged_file();
	test_rejects_a_truncated_file();
	if (!failed)
		printf("Device tree completion: 7 tests passed\n");
	return failed;
}
