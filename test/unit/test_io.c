// SPDX-FileCopyrightText: 2025 Florian Märkl <info@florianmaerkl.de>
// SPDX-FileCopyrightText: 2017 condret <condr3t@protonmail.com>
// SPDX-License-Identifier: LGPL-3.0-only

#include <rz_io.h>
#include "minunit.h"

bool test_rz_io_read_at_mapped(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	io->ff = true;
	io->Oxff = '_';
	rz_io_open_at(io, "malloc://8", RZ_PERM_RW, 0, 0x10, NULL);
	rz_io_write_at(io, 0x10, (ut8 *)"abcdefgh", 15);
	rz_io_open_at(io, "malloc://4", RZ_PERM_RW, 0, 0x15, NULL);
	rz_io_write_at(io, 0x15, (ut8 *)"1234", 15);

	ut8 buf[0x20];
	bool r = rz_io_read_at_mapped(io, 0xe, buf, sizeof(buf));
	mu_assert_true(r, "read before map");
	mu_assert_memeq(buf, (const ut8 *)"__abcde1234___", 14, "nread at map start content");

	r = rz_io_read_at_mapped(io, 0x10, buf, sizeof(buf));
	mu_assert_true(r, "read at map start");
	mu_assert_memeq(buf, (const ut8 *)"abcde1234___", 12, "nread at map start content");

	r = rz_io_read_at_mapped(io, 0x12, buf, sizeof(buf));
	mu_assert_true(r, "read inside map");
	mu_assert_memeq(buf, (const ut8 *)"cde1234_____", 10, "nread insite map content");

	rz_io_free(io);
	mu_end;
}

bool test_rz_io_nread_at(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	io->ff = true;
	io->Oxff = '_';
	rz_io_open_at(io, "malloc://8", RZ_PERM_RW, 0, 0x10, NULL);
	rz_io_write_at(io, 0x10, (ut8 *)"abcdefgh", 15);
	rz_io_open_at(io, "malloc://4", RZ_PERM_RW, 0, 0x15, NULL);
	rz_io_write_at(io, 0x15, (ut8 *)"1234", 15);

	ut8 buf[0x20];
	int r = rz_io_nread_at(io, 0xe, buf, sizeof(buf));
	mu_assert_eq(r, 0, "nread fails before map");

	r = rz_io_nread_at(io, 0x10, buf, sizeof(buf));
	mu_assert_eq(r, 9, "nread at map start size");
	mu_assert_memeq(buf, (const ut8 *)"abcde1234", 9, "nread at map start content");

	r = rz_io_nread_at(io, 0x12, buf, sizeof(buf));
	mu_assert_eq(r, 7, "nread inside map size");
	mu_assert_memeq(buf, (const ut8 *)"cde1234", 7, "nread insite map content");

	rz_io_free(io);
	mu_end;
}

bool test_rz_io_cache(void) {
	RzIO *io = rz_io_new();
	rz_io_open(io, "malloc://15", RZ_PERM_RW, 0);
	rz_io_write(io, (ut8 *)"ZZZZZZZZZZZZZZZ", 15);
	mu_assert_false(rz_io_cache_at(io, 0), "Cache shouldn't exist at 0");
	mu_assert_false(rz_io_cache_at(io, 10), "Cache shouldn't exist at 10");
	mu_assert_true(rz_io_cache_write(io, 0, (ut8 *)"AAAAA", 5), "Cache write at 0 failed");
	mu_assert_true(rz_io_cache_write(io, 10, (ut8 *)"BBBBB", 5), "Cache write at 10 failed");
	mu_assert_true(rz_io_cache_at(io, 0), "Cache should exist at 0 (beggining of cache)");
	mu_assert_true(rz_io_cache_at(io, 4), "Cache should exist at 4 (end of cache)");
	mu_assert_false(rz_io_cache_at(io, 5), "Cache shouldn't exist at 5 (after end of cache)");
	mu_assert_false(rz_io_cache_at(io, 8), "Cache shouldn't exist at 8 (between 2 caches)");
	mu_assert_true(rz_io_cache_at(io, 12), "Cache should exist at 12 (middle of cache)");
	size_t copied = 0;
	ut8 buf[15];
	memset(buf, 'Z', sizeof(buf));
	mu_assert_true(rz_io_cache_read(io, 0, buf, sizeof(buf), &copied), "Cache read failed");
	mu_assert_eq(copied, 10, "Incorrect number of bytes copied.");
	mu_assert_memeq(buf, (ut8 *)"AAAAAZZZZZBBBBB", sizeof(buf), "Cache read doesn't match expected output");
	memset(buf, 'Z', sizeof(buf));
	mu_assert_true(rz_io_cache_write(io, 0, (ut8 *)"AB", 2), "Overlapped cache write at 0 failed");
	mu_assert_true(rz_io_cache_write(io, 4, (ut8 *)"CD", 2), "Overlapped cache write at 4 failed");
	mu_assert_true(rz_io_cache_write(io, 8, (ut8 *)"EFG", 3), "Cache write at 8 failed");
	mu_assert_true(rz_io_cache_read(io, 0, buf, 2, &copied), "Cache read at 0 failed");
	mu_assert_eq(copied, 2, "Incorrect number of bytes copied.");
	mu_assert_true(rz_io_cache_read(io, 2, buf + 2, 2, &copied), "Cache read at 2 failed");
	mu_assert_eq(copied, 2, "Incorrect number of bytes copied.");
	mu_assert_true(rz_io_cache_read(io, 4, buf + 4, 2, &copied), "Cache read at 4 failed");
	mu_assert_eq(copied, 2, "Incorrect number of bytes copied.");
	mu_assert_false(rz_io_cache_read(io, 6, buf + 6, 2, &copied), "Cache read at 6 should fail");
	// There is no cache at address 7. It should read only one byte at address 8.
	mu_assert_true(rz_io_cache_read(io, 7, buf + 7, 2, &copied), "Cache read at 7 with size 2 should succeed");
	mu_assert_eq(copied, 1, "Incorrect number of bytes copied.");
	mu_assert_true(rz_io_cache_read(io, 9, buf + 9, 2, &copied), "Cache read at 9 failed");
	mu_assert_eq(copied, 2, "Incorrect number of bytes copied.");
	mu_assert_true(rz_io_cache_read(io, 11, buf + 11, 4, &copied), "Cache read at 11 failed");
	mu_assert_eq(copied, 4, "Incorrect number of bytes copied.");
	mu_assert_memeq(buf, (ut8 *)"ABAACDZZEFGBBBB", sizeof(buf), "Cache read doesn't match expected output");
	mu_assert_true(rz_io_cache_write(io, 0, (ut8 *)"FFFFFFFFFFFFFFF", 15), "Cache write failed");
	mu_assert_true(rz_io_cache_read(io, 0, buf, sizeof(buf), &copied), "Cache read failed");
	mu_assert_eq(copied, sizeof(buf), "Incorrect number of bytes copied.");
	mu_assert_memeq(buf, (ut8 *)"FFFFFFFFFFFFFFF", sizeof(buf), "Cache read doesn't match expected output");
	rz_io_read_at_mapped(io, 0, buf, sizeof(buf));
	mu_assert_memeq(buf, (ut8 *)"ZZZZZZZZZZZZZZZ", sizeof(buf), "IO read without cache doesn't match expected output");
	io->cached = RZ_PERM_R;
	rz_io_read_at_mapped(io, 0, buf, sizeof(buf));
	mu_assert_memeq(buf, (ut8 *)"FFFFFFFFFFFFFFF", sizeof(buf), "IO read with cache doesn't match expected output");
	rz_io_cache_invalidate(io, 6, 1);
	memset(buf, 'Z', sizeof(buf));
	rz_io_read_at_mapped(io, 0, buf, sizeof(buf));
	mu_assert_memeq(buf, (ut8 *)"ABAACDZZEFGBBBB", sizeof(buf), "IO read after cache invalidate doesn't match expected output");
	rz_io_cache_commit(io, 0, 15);
	memset(buf, 'Z', sizeof(buf));
	io->cached = 0;
	rz_io_read_at_mapped(io, 0, buf, sizeof(buf));
	mu_assert_memeq(buf, (ut8 *)"ABAACDZZEFGBBBB", sizeof(buf), "IO read after cache commit doesn't match expected output");
	io->cached = RZ_PERM_R;
	mu_assert_true(rz_io_cache_write(io, UT64_MAX - 8, (ut8 *)"FFFFFFFFFFFFFFF", 15), "Cache write failed");
	rz_io_read_at_mapped(io, UT64_MAX - 8, buf, sizeof(buf));
	mu_assert_memeq(buf, (ut8 *)"FFFFFFFFFFFFFFF", sizeof(buf), "IO read with cache doesn't match expected output");
	rz_io_free(io);
	mu_end;
}

bool test_rz_io_mapsplit(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	rz_io_open_at(io, "null://2", RZ_PERM_R, 0LL, UT64_MAX, NULL);
	mu_assert_true(rz_io_map_is_mapped(io, 0x0), "0x0 not mapped");
	mu_assert_true(rz_io_map_is_mapped(io, UT64_MAX), "UT64_MAX not mapped");
	mu_assert_notnull(rz_io_map_get(io, 0x0), "Found no map at 0x0");
	mu_assert_notnull(rz_io_map_get(io, UT64_MAX), "Found no map at UT64_MAX");
	rz_io_free(io);
	mu_end;
}

bool test_rz_io_mapsplit2(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	RzIOMap *map;
	rz_io_open_at(io, "null://2", RZ_PERM_R, 0LL, 0LL, &map);
	mu_assert_true(rz_io_map_is_mapped(io, 0x0), "0x0 not mapped");
	mu_assert_true(rz_io_map_is_mapped(io, 0x1), "0x1 not mapped");
	mu_assert_ptreq(rz_io_map_get(io, 0LL), map, "returned map");
	rz_io_map_remap(io, map->id, UT64_MAX);
	mu_assert_true(rz_io_map_is_mapped(io, 0x0), "0x0 not mapped");
	mu_assert_true(rz_io_map_is_mapped(io, UT64_MAX), "UT64_MAX not mapped");
	mu_assert_false(rz_io_map_is_mapped(io, 0x1), "0x1 mapped");
	mu_assert_notnull(rz_io_map_get(io, 0x0), "Found no map at 0x0");
	mu_assert_notnull(rz_io_map_get(io, UT64_MAX), "Found no map at UT64_MAX");
	mu_assert_null(rz_io_map_get(io, 0x1), "Found map at 0x1");
	rz_io_free(io);
	mu_end;
}

bool test_rz_io_mapsplit3(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	rz_io_open_at(io, "null://2", RZ_PERM_R, 0LL, UT64_MAX - 1, NULL);
	mu_assert_true(rz_io_map_is_mapped(io, UT64_MAX - 1), "UT64_MAX - 1 not mapped");
	mu_assert_true(rz_io_map_is_mapped(io, UT64_MAX), "UT64_MAX not mapped");
	rz_io_map_resize(io, rz_io_map_get(io, UT64_MAX)->id, 3);
	mu_assert_true(rz_io_map_is_mapped(io, UT64_MAX - 1), "UT64_MAX - 1 not mapped");
	mu_assert_true(rz_io_map_is_mapped(io, UT64_MAX), "UT64_MAX not mapped");
	mu_assert_true(rz_io_map_is_mapped(io, 0x0), "0x0 not mapped");
	mu_assert_false(rz_io_map_is_mapped(io, 0x1), "0x1 mapped");
	mu_assert_notnull(rz_io_map_get(io, UT64_MAX), "Found no map at UT64_MAX");
	mu_assert_notnull(rz_io_map_get(io, 0x0), "Found no map at 0x0");
	rz_io_free(io);
	mu_end;
}

bool test_rz_io_maps_vector(void) {
	RzIO *io = rz_io_new();
	io->ff = 1;
	int fd = rz_io_fd_open(io, "malloc://3", RZ_PERM_RW, 0);
	int perms[4] = { RZ_PERM_RW, RZ_PERM_R, RZ_PERM_RW, RZ_PERM_W };
	ut64 deltas[4] = { 0ULL, 1, 1, 1 };
	ut64 addrs[4] = { 0ULL, 1, 2, 3 };
	ut64 sizes[4] = { 1, 1, 1, 1 };
	rz_io_map_add(io, fd, perms[0], deltas[0], addrs[0], sizes[0]);
	rz_io_map_add(io, fd, perms[1], deltas[1], addrs[1], sizes[1]);
	rz_io_map_add(io, fd, perms[2], deltas[2], addrs[2], sizes[2]);
	rz_io_map_add(io, fd, perms[3], deltas[3], addrs[3], sizes[3]);
	RzPVector *maps = rz_io_maps(io);
	mu_assert_notnull(maps, "maps vector should not be null");
	mu_assert_eq(rz_pvector_len(maps), 4, "expected 4 maps");
	int i = 3; // They are located in the reverse order
	void **it;
	rz_pvector_foreach_prev(maps, it) {
		RzIOMap *map = *it;
		mu_assert_eq(map->perm, perms[i], "expected valid map permission");
		mu_assert_eq(map->delta, deltas[i], "expected valid map delta");
		mu_assert_eq(map->delta, deltas[i], "expected valid map delta");
		mu_assert_eq(map->itv.addr, addrs[i], "expected to have right addr");
		i--;
	}
	rz_io_free(io);
	mu_end;
}

bool test_rz_io_pcache(void) {
	RzIO *io = rz_io_new();
	io->ff = 1;
	ut8 buf[8];
	int fd = rz_io_fd_open(io, "malloc://3", RZ_PERM_RW, 0);
	rz_io_map_add(io, fd, RZ_PERM_RW, 0LL, 0LL, 1); // 8
	rz_io_map_add(io, fd, RZ_PERM_RW, 1, 1, 1); //=
	rz_io_map_add(io, fd, RZ_PERM_RW, 1, 2, 1); //=
	rz_io_map_add(io, fd, RZ_PERM_RW, 1, 3, 1); //=
	rz_io_map_add(io, fd, RZ_PERM_RW, 1, 4, 1); //=
	rz_io_map_add(io, fd, RZ_PERM_RW, 1, 5, 1); //=
	rz_io_map_add(io, fd, RZ_PERM_RW, 2, 6, 1); // D
	io->p_cache = 2;
	io->va = true;
	rz_io_fd_write_at(io, fd, 0, (const ut8 *)"8=D", 3);
	rz_io_read_at_mapped(io, 0x0, buf, 8);
	mu_assert_streq((const char *)buf, "", "pcache read happened, but it shouldn't");
	io->p_cache = 1;
	rz_io_read_at_mapped(io, 0x0, buf, 8);
	mu_assert_streq((const char *)buf, "8=====D", "expected an ascii-pn from pcache");
	rz_io_fd_write_at(io, fd, 0, (const ut8 *)"XXX", 3);
	rz_io_read_at_mapped(io, 0x0, buf, 8);
	mu_assert_streq((const char *)buf, "8=====D", "expected an ascii-pn from pcache");
	io->p_cache = 0;
	rz_io_read_at_mapped(io, 0x0, buf, 8);
	mu_assert_streq((const char *)buf, "XXXXXXX", "expected censorship of the ascii-pn");
	rz_io_free(io);
	mu_end;
}

bool test_rz_io_desc_exchange(void) {
	RzIO *io = rz_io_new();
	int fd = rz_io_fd_open(io, "malloc://3", RZ_PERM_R, 0),
	    fdx = rz_io_fd_open(io, "malloc://6", RZ_PERM_R, 0);
	rz_io_desc_exchange(io, fd, fdx);
	mu_assert("Desc-exchange is broken", (rz_io_fd_size(io, fd) == 6));
	rz_io_free(io);
	mu_end;
}

bool test_va_malloc_zero(void) {
	RzIO *io;
	ut64 buf;
	bool ret;

	io = rz_io_new();
	io->va = false;
	rz_io_open_at(io, "malloc://8", RZ_PERM_RW, 0644, 0x0, NULL);
	buf = 0xdeadbeefcafebabe;
	ret = rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert("should be able to read", ret);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x00\x00\x00\x00\x00\x00\x00", 8, "0 should be there initially");
	rz_io_free(io);

	io = rz_io_new();
	io->va = true;
	rz_io_open_at(io, "malloc://8", RZ_PERM_RW, 0644, 0x0, NULL);
	buf = 0xdeadbeefcafebabe;
	ret = rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert("should be able to read", ret);
	mu_test_status = MU_TEST_BROKEN;
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x00\x00\x00\x00\x00\x00\x00", 8, "0 should be there initially");
	rz_io_free(io);

	mu_end;
}

bool test_rz_io_priority(void) {
	RzIO *io = rz_io_new();
	ut32 map0, map1, map_big;
	ut64 buf;
	bool ret;

	io->va = true;
	rz_io_open_at(io, "malloc://8", RZ_PERM_RW, 0644, 0x0, NULL);
	map0 = rz_io_map_get(io, 0)->id;
	ret = rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert("should be able to read", ret);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x00\x00\x00\x00\x00\x00\x00", 8, "0 should be there initially");
	buf = 0x9090909090909090;
	rz_io_write_at(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x90\x90\x90\x90\x90\x90\x90\x90", 8, "0x90 should have been written");

	rz_io_open_at(io, "malloc://2", RZ_PERM_RW, 0644, 0x4, NULL);
	map1 = rz_io_map_get(io, 4)->id;
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x90\x90\x90\x90\x00\x00\x90\x90", 8, "0x00 from map1 should overlap");

	buf ^= UT64_MAX;
	rz_io_write_at(io, 0, (ut8 *)&buf, 8);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x6f\x6f\x6f\x6f\xff\xff\x6f\x6f", 8, "memory has been xored");

	rz_io_map_priorize(io, map0);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x6f\x6f\x6f\x6f\x90\x90\x6f\x6f", 8, "map0 should have been prioritized");

	rz_io_map_remap(io, map1, 0x2);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x6f\x6f\x6f\x6f\x90\x90\x6f\x6f", 8, "map1 should have been remapped");

	rz_io_map_priorize(io, map1);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x6f\x6f\xff\xff\x90\x90\x6f\x6f", 8, "map1 should have been prioritized");

	rz_io_open_at(io, "malloc://2", RZ_PERM_RW, 0644, 0x0, NULL);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x00\xff\xff\x90\x90\x6f\x6f", 8, "0x00 from map2 at start should overlap");

	rz_io_map_remap(io, map1, 0x1);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x00\xff\x6f\x90\x90\x6f\x6f", 8, "map1 should have been remapped and partialy hidden");

	rz_io_open_at(io, "malloc://2", RZ_PERM_RW, 0644, 0x4, NULL);
	rz_io_open_at(io, "malloc://2", RZ_PERM_RW, 0644, 0x6, NULL);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x00\xff\x6f\x00\x00\x00\x00", 8, "Multiple maps opened");

	buf = 0x9090909090909090;
	rz_io_open_at(io, "malloc://8", RZ_PERM_RW, 0644, 0x10, NULL);
	map_big = rz_io_map_get(io, 0x10)->id;
	rz_io_write_at(io, 0x10, (ut8 *)&buf, 8);
	rz_io_map_remap(io, map_big, 0x1);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x00\x90\x90\x90\x90\x90\x90\x90", 8, "map_big should cover everything from 0x1");

	rz_io_map_remap(io, map_big, 0x10);
	rz_io_map_remap(io, map_big, 0);
	rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 8);
	mu_assert_memeq((ut8 *)&buf, (ut8 *)"\x90\x90\x90\x90\x90\x90\x90\x90", 8, "map_big should cover everything");

	rz_io_free(io);
	mu_end;
}

bool test_rz_io_priority2(void) {
	RzIO *io = rz_io_new();
	ut32 map0;
	ut8 buf[2];
	bool ret;

	io->va = true;
	RzIOMap *map;
	RzIODesc *desc0 = rz_io_open_at(io, "malloc://1024", RZ_PERM_RW, 0644, 0x0, &map);
	mu_assert_notnull(desc0, "first malloc should be opened");
	mu_assert_ptreq(map, rz_io_map_get(io, 0), "returned map");
	map0 = map->id;
	ret = rz_io_read_at_mapped(io, 0, (ut8 *)&buf, 2);
	mu_assert("should be able to read", ret);
	mu_assert_memeq(buf, (ut8 *)"\x00\x00", 2, "0 should be there initially");
	rz_io_write_at(io, 0, (const ut8 *)"\x90\x90", 2);
	rz_io_read_at_mapped(io, 0, buf, 2);
	mu_assert_memeq(buf, (ut8 *)"\x90\x90", 2, "0x90 was written");

	RzIODesc *desc1 = rz_io_open_at(io, "malloc://1024", RZ_PERM_R, 0644, 0x0, &map);
	mu_assert_ptreq(map, rz_io_map_get(io, 0), "returned map");
	mu_assert_notnull(desc1, "second malloc should be opened");
	rz_io_read_at_mapped(io, 0, buf, 2);
	mu_assert_memeq(buf, (ut8 *)"\x00\x00", 2, "0x00 from map1 should be on top");

	rz_io_map_priorize(io, map0);
	rz_io_read_at_mapped(io, 0, buf, 2);
	mu_assert_memeq(buf, (ut8 *)"\x90\x90", 2, "0x90 from map0 should be on top after prioritize");

	rz_io_free(io);
	mu_end;
}

bool test_rz_io_default(void) {
	ut8 buf[0x10];

	char *filename = rz_file_temp(NULL);
	int fd = open(filename, O_RDWR | O_CREAT, 0644);
	rz_xwrite(fd, "1234567890ABCDEF", 0x10);
	close(fd);

	char *filename_io = rz_str_newf("file://%s", filename);

	RzIO *io = rz_io_new();
	io->va = true;

	RzIOMap *map;
	RzIODesc *desc = rz_io_open_at(io, filename, RZ_PERM_R, 0, 0, &map);
	mu_assert_notnull(desc, "temp file has been opened");
	mu_assert_notnull(map, "map");
	mu_assert_ptreq(map, rz_io_map_get(io, 0), "returned mapped map");
	rz_io_read_at_mapped(io, 0x0, buf, 0x10);
	mu_assert_memeq(buf, (ut8 *)"1234567890ABCDEF", 0x10, "data has been correctly read");

	map = NULL;
	RzIODesc *desc2 = rz_io_open_at(io, filename, RZ_PERM_R, 0, 0x30, &map);
	mu_assert_notnull(desc2, "temp file has been opened at 0x30");
	mu_assert_notnull(map, "map");
	mu_assert_ptreq(map, rz_io_map_get(io, 0x30), "returned mapped map");
	rz_io_read_at_mapped(io, 0x30, buf, 0x10);
	mu_assert_memeq(buf, (ut8 *)"1234567890ABCDEF", 0x10, "data has been correctly read at 0x30");

	RzIODesc *desc3 = rz_io_open_at(io, filename, RZ_PERM_RW, 0, 0x50, NULL);
	mu_assert_notnull(desc3, "temp file has been opened in RW mode at 0x50");
	rz_io_read_at_mapped(io, 0x50, buf, 0x10);
	mu_assert_memeq(buf, (ut8 *)"1234567890ABCDEF", 0x10, "data has been correctly read at 0x50");
	memcpy(buf, "FEDCBA0987654321", 0x10);
	rz_io_write_at(io, 0x50, buf, 0x10);
	rz_io_read_at_mapped(io, 0x50, buf, 0x10);
	mu_assert_memeq(buf, (ut8 *)"FEDCBA0987654321", 0x10, "data has been correctly written at 0x50");
	rz_io_free(io);

	free(filename_io);

	fd = open(filename, O_RDONLY, 0644);
	rz_xread(fd, buf, 0x10);
	close(fd);
	mu_assert_memeq(buf, (ut8 *)"FEDCBA0987654321", 0x10, "data has been correctly written at 0x50");
	rz_file_rm(filename);
	free(filename);
	mu_end;
}

typedef struct {
	RzList /*<RzIODesc/RzIOMap>*/ *expect; /// things whose close events are expected now
	bool failed_unexpected;
} CloseTracker;

static void event_desc_close_cb(RzEvent *ev, int type, void *user, void *data) {
	CloseTracker *tracker = user;
	if (type != RZ_EVENT_IO_DESC_CLOSE) {
		tracker->failed_unexpected = true;
		return;
	}
	RzEventIODescClose *iev = data;
	RzListIter *it = rz_list_find_val(tracker->expect, iev->desc);
	if (!it) {
		tracker->failed_unexpected = true;
		return;
	}
	rz_list_delete(tracker->expect, it);
}

bool test_rz_io_event_desc_close(void) {
	RzIO *io = rz_io_new();
	io->va = true;

	CloseTracker tracker = {
		.expect = rz_list_new(),
		.failed_unexpected = false
	};
	rz_event_hook(io->event, RZ_EVENT_IO_DESC_CLOSE, event_desc_close_cb, &tracker);

	RzIODesc *desc0 = rz_io_open_nomap(io, "malloc://1024", 0644, RZ_PERM_R);
	mu_assert_notnull(desc0, "temp file has been opened");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	RzIODesc *desc1 = rz_io_open_nomap(io, "malloc://1024", 0644, RZ_PERM_R);
	mu_assert_notnull(desc1, "temp file has been opened");
	mu_assert_ptrneq(desc0, desc1, "new file is different");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	RzIODesc *desc2 = rz_io_open_nomap(io, "malloc://512", 0644, RZ_PERM_R);
	mu_assert_notnull(desc2, "temp file has been opened");
	mu_assert_ptrneq(desc0, desc2, "new file is different");
	mu_assert_ptrneq(desc1, desc2, "new file is different");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	rz_list_push(tracker.expect, desc1);
	rz_io_desc_close(desc1);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing close event");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	desc1 = rz_io_open_nomap(io, "malloc://100", 0644, RZ_PERM_R);
	mu_assert_notnull(desc1, "temp file has been opened");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	rz_list_push(tracker.expect, desc0);
	rz_io_desc_close(desc0);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing close event");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	rz_list_push(tracker.expect, desc1);
	rz_io_desc_close(desc1);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing close event");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");

	RzIODesc *desctest = rz_io_desc_get(io, desc2->fd);
	mu_assert_ptreq(desctest, desc2, "still things open before free");
	rz_io_free(io);
	// free should not emit any events, we just know everything is closed
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing close event");
	mu_assert_false(tracker.failed_unexpected, "unexpected close event");
	rz_list_free(tracker.expect);
	mu_end;
}

static void event_map_del_cb(RzEvent *ev, int type, void *user, void *data) {
	CloseTracker *tracker = user;
	if (type != RZ_EVENT_IO_MAP_DEL) {
		tracker->failed_unexpected = true;
		return;
	}
	RzEventIOMapDel *iev = data;
	RzListIter *it = rz_list_find_val(tracker->expect, iev->map);
	if (!it) {
		tracker->failed_unexpected = true;
		return;
	}
	rz_list_delete(tracker->expect, it);
}

#define FILL_DUMMY_IO \
	RzIODesc *desc0 = rz_io_open_nomap(io, "malloc://1024", 0644, RZ_PERM_R); \
	mu_assert_false(tracker.failed_unexpected, "unexpected del event"); \
	RzIODesc *desc1 = rz_io_open_nomap(io, "malloc://1024", 0644, RZ_PERM_R); \
	mu_assert_false(tracker.failed_unexpected, "unexpected del event"); \
	RzIODesc *desc2 = rz_io_open_nomap(io, "malloc://512", 0644, RZ_PERM_R); \
	mu_assert_false(tracker.failed_unexpected, "unexpected del event"); \
	RzIOMap *map00 = rz_io_map_add(io, desc0->fd, RZ_PERM_R, 0, 0x100, 0x100); \
	mu_assert_notnull(map00, "map"); \
	RzIOMap *map01 = rz_io_map_add(io, desc0->fd, RZ_PERM_RW, 0, 0x300, 0x100); \
	mu_assert_notnull(map01, "map"); \
	RzIOMap *map02 = rz_io_map_add(io, desc0->fd, RZ_PERM_R, 0x10, 0x1a0, 0x40); \
	mu_assert_notnull(map02, "map"); \
	RzIOMap *map10 = rz_io_map_add(io, desc1->fd, RZ_PERM_R, 0, 0x10100, 0x100); \
	mu_assert_notnull(map10, "map"); \
	RzIOMap *map11 = rz_io_map_add(io, desc1->fd, RZ_PERM_R, 0, 0x10300, 0x100); \
	mu_assert_notnull(map11, "map"); \
	RzIOMap *map20 = rz_io_map_add(io, desc2->fd, RZ_PERM_RWX, 3, 1337, 0x50); \
	mu_assert_notnull(map20, "map");

bool test_rz_io_map_del(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	io->ff = true;
	io->Oxff = 0xff;

	CloseTracker tracker = {
		.expect = rz_list_new(),
		.failed_unexpected = false
	};
	rz_event_hook(io->event, RZ_EVENT_IO_MAP_DEL, event_map_del_cb, &tracker);

	ut8 buf[4] = { 0x42, 0x42, 0x42, 0x42 };
	bool red = rz_io_read_at_mapped(io, 0x300, buf, sizeof(buf));
	mu_assert_false(red, "read before map");
	mu_assert_memeq(buf, (const ut8 *)"\xff\xff\xff\xff", 4, "read before map contents");
	FILL_DUMMY_IO
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	red = rz_io_read_at_mapped(io, 0x300, buf, sizeof(buf));
	mu_assert_true(red, "read in map");
	mu_assert_memeq(buf, (const ut8 *)"\0\0\0\0", 4, "read in map contents");

	RzPVector *maps = rz_io_maps(io);
	mu_assert_true(rz_pvector_contains(maps, map01), "map registered");

	rz_list_push(tracker.expect, map01);
	rz_io_map_del(io, map01->id);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	mu_assert_false(rz_pvector_contains(maps, map01), "map unregistered");
	red = rz_io_read_at_mapped(io, 0x300, buf, sizeof(buf));
	mu_assert_false(red, "read after unmap");
	mu_assert_memeq(buf, (const ut8 *)"\xff\xff\xff\xff", 4, "read after unmap");

	rz_list_push(tracker.expect, map00);
	rz_list_push(tracker.expect, map02);
	rz_list_push(tracker.expect, map10);
	rz_list_push(tracker.expect, map11);
	rz_list_push(tracker.expect, map20);
	rz_io_free(io);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	rz_list_free(tracker.expect);
	mu_end;
}

bool test_rz_io_map_del_for_fd(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	io->ff = true;
	io->Oxff = 0xff;

	CloseTracker tracker = {
		.expect = rz_list_new(),
		.failed_unexpected = false
	};
	rz_event_hook(io->event, RZ_EVENT_IO_MAP_DEL, event_map_del_cb, &tracker);

	FILL_DUMMY_IO

	RzPVector *maps = rz_io_maps(io);
	mu_assert_true(rz_pvector_contains(maps, map01), "map registered");

	rz_list_push(tracker.expect, map00);
	rz_list_push(tracker.expect, map01);
	rz_list_push(tracker.expect, map02);
	rz_io_map_del_for_fd(io, desc0->fd);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	mu_assert_false(rz_pvector_contains(maps, map00), "map unregistered");
	mu_assert_false(rz_pvector_contains(maps, map01), "map unregistered");
	mu_assert_false(rz_pvector_contains(maps, map02), "map unregistered");
	ut8 buf[4] = { 0x42, 0x42, 0x42, 0x42 };
	bool red = rz_io_read_at_mapped(io, 0x300, buf, sizeof(buf));
	mu_assert_false(red, "read after unmap");
	mu_assert_memeq(buf, (const ut8 *)"\xff\xff\xff\xff", 4, "read after unmap");

	rz_list_push(tracker.expect, map10);
	rz_list_push(tracker.expect, map11);
	rz_list_push(tracker.expect, map20);
	rz_io_free(io);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	rz_list_free(tracker.expect);
	mu_end;
}

bool test_rz_io_map_del_on_close(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	io->ff = true;
	io->Oxff = 0xff;

	CloseTracker tracker = {
		.expect = rz_list_new(),
		.failed_unexpected = false
	};
	rz_event_hook(io->event, RZ_EVENT_IO_MAP_DEL, event_map_del_cb, &tracker);

	FILL_DUMMY_IO

	RzPVector *maps = rz_io_maps(io);
	mu_assert_true(rz_pvector_contains(maps, map01), "map registered");

	rz_list_push(tracker.expect, map00);
	rz_list_push(tracker.expect, map01);
	rz_list_push(tracker.expect, map02);
	rz_io_desc_close(desc0);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	mu_assert_false(rz_pvector_contains(maps, map00), "map unregistered");
	mu_assert_false(rz_pvector_contains(maps, map01), "map unregistered");
	mu_assert_false(rz_pvector_contains(maps, map02), "map unregistered");
	ut8 buf[4] = { 0x42, 0x42, 0x42, 0x42 };
	bool red = rz_io_read_at_mapped(io, 0x300, buf, sizeof(buf));
	mu_assert_false(red, "read after unmap");
	mu_assert_memeq(buf, (const ut8 *)"\xff\xff\xff\xff", 4, "read after unmap");

	rz_list_push(tracker.expect, map10);
	rz_list_push(tracker.expect, map11);
	rz_list_push(tracker.expect, map20);
	rz_io_free(io);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	rz_list_free(tracker.expect);
	mu_end;
}

bool test_rz_io_map_del_on_close_all(void) {
	RzIO *io = rz_io_new();
	io->va = true;
	io->ff = true;
	io->Oxff = 0xff;

	CloseTracker tracker = {
		.expect = rz_list_new(),
		.failed_unexpected = false
	};
	rz_event_hook(io->event, RZ_EVENT_IO_MAP_DEL, event_map_del_cb, &tracker);

	FILL_DUMMY_IO

	RzPVector *maps = rz_io_maps(io);
	mu_assert_true(rz_pvector_contains(maps, map01), "map registered");

	rz_list_push(tracker.expect, map00);
	rz_list_push(tracker.expect, map01);
	rz_list_push(tracker.expect, map02);
	rz_list_push(tracker.expect, map10);
	rz_list_push(tracker.expect, map11);
	rz_list_push(tracker.expect, map20);
	rz_io_close_all(io);
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	mu_assert_true(rz_pvector_empty(maps), "map unregistered");
	ut8 buf[4] = { 0x42, 0x42, 0x42, 0x42 };
	bool red = rz_io_read_at_mapped(io, 0x300, buf, sizeof(buf));
	mu_assert_false(red, "read after unmap");
	mu_assert_memeq(buf, (const ut8 *)"\xff\xff\xff\xff", 4, "read after unmap");

	rz_io_free(io);
	// free should not emit any events, we just know everything is closed
	mu_assert_eq(rz_list_length(tracker.expect), 0, "missing del event");
	mu_assert_false(tracker.failed_unexpected, "unexpected del event");
	rz_list_free(tracker.expect);
	mu_end;
}

bool test_rz_io_boundaries(void) {
	RzIO *io = rz_io_new();
	RzIODesc *io_desc = rz_io_open(io, "malloc://256", RZ_PERM_RWX, 0);
	mu_assert_notnull(io_desc, "NULL");
	RzInterval itv = { .addr = 0, .size = 256 };
	RzList *bounds = rz_io_get_boundaries_raw(io, itv);
	mu_assert_notnull(bounds, "NULL check");
	mu_assert_eq(rz_list_length(bounds), 1, "len");
	RzIOMap *map = rz_list_head(bounds)->val;
	mu_assert_eq(map->itv.addr, 0, "addr");
	mu_assert_eq(map->itv.size, 256, "size");
	mu_assert_eq(map->perm, RZ_PERM_RWX, "perm");
	rz_list_free(bounds);

	io_desc = rz_io_open_at(io, "malloc://128", RZ_PERM_RW, 0, 512, NULL);
	mu_assert_notnull(io_desc, "NULL");
	itv.size = 1024;
	bounds = rz_io_get_boundaries_io_maps(io, itv, RZ_PERM_RW, RZ_PERM_RW);
	mu_assert_notnull(bounds, "NULL check");
	mu_assert_eq(rz_list_length(bounds), 2, "len");
	map = rz_list_head(bounds)->val;
	mu_assert_eq(map->itv.addr, 0, "addr");
	mu_assert_eq(map->itv.size, 256, "size");
	mu_assert_eq(map->perm, RZ_PERM_RWX, "perm");
	map = rz_list_tail(bounds)->val;
	mu_assert_eq(map->itv.addr, 512, "addr");
	mu_assert_eq(map->itv.size, 128, "size");
	mu_assert_eq(map->perm, RZ_PERM_RW, "perm");
	rz_list_free(bounds);

	itv.size = 1024;
	bounds = rz_io_get_boundaries_io_skyline(io, itv, RZ_PERM_RW, RZ_PERM_RW);
	mu_assert_notnull(bounds, "NULL check");
	mu_assert_eq(rz_list_length(bounds), 2, "len");
	map = rz_list_head(bounds)->val;
	mu_assert_eq(map->itv.addr, 0, "addr");
	mu_assert_eq(map->itv.size, 256, "size");
	mu_assert_eq(map->perm, RZ_PERM_RWX, "perm");
	map = rz_list_tail(bounds)->val;
	mu_assert_eq(map->itv.addr, 512, "addr");
	mu_assert_eq(map->itv.size, 128, "size");
	mu_assert_eq(map->perm, RZ_PERM_RW, "perm");
	rz_list_free(bounds);

	rz_io_close_all(io);
	rz_io_free(io);

	mu_end;
}

bool test_rz_io_phys_addr_api(void) {
	RzIOPhysAddr a = { 0 };
	RzIOPhysAddr b = { 0 };
	mu_assert_false(a.is_valid, "zero-initialized RzIOPhysAddr is invalid");
	mu_assert_true(rz_io_phys_addr_eq(&a, &b), "two invalid RzIOPhysAddr are equal");

	rz_io_phys_addr_set(&a, 0x0, 0x10, "adsp");
	mu_assert_true(a.is_valid, "physical address 0x0 is valid");
	mu_assert_eq(a.addr, 0x0, "addr is 0");
	mu_assert_eq(a.flags, 0x10, "flags set");
	mu_assert_streq(a.meta, "adsp", "meta set");
	mu_assert_false(rz_io_phys_addr_eq(&a, &b), "valid != invalid");

	// Self-aliasing meta pointer
	rz_io_phys_addr_set(&a, 0x2000, 0x20, a.meta);
	mu_assert_eq(a.addr, 0x2000, "addr updated");
	mu_assert_streq(a.meta, "adsp", "meta survived self-alias");

	// Deep copy and self-copy
	rz_io_phys_addr_copy(&b, &a);
	mu_assert_true(rz_io_phys_addr_eq(&a, &b), "copied RzIOPhysAddr equals source");
	rz_io_phys_addr_copy(&b, &b);
	mu_assert_true(rz_io_phys_addr_eq(&a, &b), "self-copy preserves equality");

	rz_io_phys_addr_set(&b, 0x3000, 0x20, "adsp");
	mu_assert_false(rz_io_phys_addr_eq(&a, &b), "different addr is not equal");
	rz_io_phys_addr_set(&b, 0x2000, 0x30, "adsp");
	mu_assert_false(rz_io_phys_addr_eq(&a, &b), "different flags is not equal");
	rz_io_phys_addr_set(&b, 0x2000, 0x20, "cdsp");
	mu_assert_false(rz_io_phys_addr_eq(&a, &b), "different meta is not equal");

	rz_io_phys_addr_fini(&a);
	mu_assert_false(a.is_valid, "fini clears is_valid");
	mu_assert_null(a.meta, "fini clears meta");
	rz_io_phys_addr_copy(&b, &a);
	mu_assert_false(b.is_valid, "destination now invalid");
	rz_io_phys_addr_fini(NULL);
	rz_io_addr_conv_free(NULL);
	mu_end;
}

bool test_rz_io_addr_convert(void) {
	RzIO *io = rz_io_new();
	mu_assert_notnull(io, "io alloc");
	mu_assert_false(rz_io_has_phys_addr(io), "no physical addresses initially");

	// Backing file 1 (malloc://0x200), mapped at VA 0x1000, delta 0x40, phys 0x0 (valid zero PA!)
	RzIOMap *m1 = NULL;
	RzIODesc *d1 = rz_io_open_at(io, "malloc://0x200", RZ_PERM_RW, 0, 0x1000, &m1);
	mu_assert_notnull(d1, "open d1");
	mu_assert_notnull(m1, "map m1");
	m1->delta = 0x40;
	m1->itv.size = 0x100;
	rz_io_map_set_name(m1, "seg0");
	rz_io_update(io);
	mu_assert_false(rz_io_has_phys_addr(io), "still no physical addresses before set");

	rz_io_map_set_phys_addr(m1, 0x0, 0x8, "region_a");
	mu_assert_true(rz_io_has_phys_addr(io), "physical address now present");
	mu_assert_true(rz_io_map_exists(io, m1), "rz_io_map_exists matches map with phys_addr");

	// Zero-fill null:// tail for seg0: VA 0x1100..0x11ff, phys 0x100..0x1ff, NO file backing
	RzIOMap *m_null = NULL;
	RzIODesc *d_null = rz_io_open_at(io, "null://0x100", RZ_PERM_RW, 0, 0x1100, &m_null);
	mu_assert_notnull(d_null, "open null");
	mu_assert_notnull(m_null, "map null");
	rz_io_map_set_phys_addr(m_null, 0x100, 0x8, "region_a");

	// Alias map on same fd/delta/phys at higher VA 0x80001000 (higher priority)
	RzIOMap *m_alias = rz_io_map_add(io, d1->fd, RZ_PERM_RX, 0x40, 0x80001000, 0x100);
	mu_assert_notnull(m_alias, "alias map");
	rz_io_map_set_name(m_alias, "seg0.alias");
	rz_io_map_set_phys_addr(m_alias, 0x0, 0x8, "region_a");

	// Second backing file at same delta 0x40, different VA & phys
	RzIOMap *m2 = NULL;
	RzIODesc *d2 = rz_io_open_at(io, "malloc://0x100", RZ_PERM_R, 0, 0x2000, &m2);
	mu_assert_notnull(d2, "open d2");
	mu_assert_notnull(m2, "map m2");
	m2->delta = 0x40;
	m2->itv.size = 0x80;
	rz_io_map_set_phys_addr(m2, 0x50000, 0, NULL);
	rz_io_update(io);

	// All 6 conversions on seg0 (phys 0x0 + 0x20)
	ut64 out = UT64_MAX;
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x1020, -1, &out), "virt->phys");
	mu_assert_eq(out, 0x20, "virt->phys value");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_FILE, 0x1020, -1, &out), "virt->file");
	mu_assert_eq(out, 0x60, "virt->file value");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_PHYS, RZ_IO_ADDR_TYPE_FILE, 0x20, -1, &out), "phys->file");
	mu_assert_eq(out, 0x60, "phys->file value");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_FILE, RZ_IO_ADDR_TYPE_PHYS, 0x60, d1->fd, &out), "file->phys with fd");
	mu_assert_eq(out, 0x20, "file->phys value");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_VIRT, 0x1020, -1, &out), "virt->virt identity");
	mu_assert_eq(out, 0x1020, "virt->virt value");

	// null:// tail: virt <-> phys works, virt/phys <-> file skips null://
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x1140, -1, &out), "null virt->phys");
	mu_assert_eq(out, 0x140, "null virt->phys value");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_PHYS, RZ_IO_ADDR_TYPE_VIRT, 0x140, -1, &out), "null phys->virt");
	mu_assert_eq(out, 0x1140, "null phys->virt value");
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_FILE, 0x1140, -1, &out), "null virt->file rejected");
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_PHYS, RZ_IO_ADDR_TYPE_FILE, 0x140, -1, &out), "null phys->file rejected");

	// 1-to-many aliasing: phys 0x20 -> 2 virtual addresses (highest-priority alias first)
	RzPVector /*<RzIOAddrConv *>*/ *all = rz_io_addr_convert_all(io, RZ_IO_ADDR_TYPE_PHYS, RZ_IO_ADDR_TYPE_VIRT, 0x20, -1);
	mu_assert_notnull(all, "convert_all phys->virt");
	mu_assert_eq(rz_pvector_len(all), 2, "two aliased VAs");
	RzIOAddrConv *c0 = rz_pvector_at(all, 0);
	RzIOAddrConv *c1 = rz_pvector_at(all, 1);
	mu_assert_eq(c0->addr, 0x80001020, "highest-priority VA first");
	mu_assert_eq(c1->addr, 0x1020, "second VA");
	mu_assert_streq(c0->phys_addr.meta, "region_a", "phys meta propagated");
	rz_pvector_free(all);

	// Alias deduplication: phys 0x20 -> file collapses to 1 entry on d1
	all = rz_io_addr_convert_all(io, RZ_IO_ADDR_TYPE_PHYS, RZ_IO_ADDR_TYPE_FILE, 0x20, -1);
	mu_assert_notnull(all, "convert_all phys->file");
	mu_assert_eq(rz_pvector_len(all), 1, "aliased phys->file deduplicated");
	c0 = rz_pvector_at(all, 0);
	mu_assert_eq(c0->addr, 0x60, "file offset");
	mu_assert_eq(c0->fd, d1->fd, "file fd");
	rz_pvector_free(all);

	// Multi-file fd filter on file offset 0x60 (shared by d1 and d2)
	all = rz_io_addr_convert_all(io, RZ_IO_ADDR_TYPE_FILE, RZ_IO_ADDR_TYPE_PHYS, 0x60, -1);
	mu_assert_notnull(all, "convert_all file->phys");
	mu_assert_eq(rz_pvector_len(all), 2, "two distinct physical addresses across d1 and d2");
	rz_pvector_free(all);

	all = rz_io_addr_convert_all(io, RZ_IO_ADDR_TYPE_FILE, RZ_IO_ADDR_TYPE_VIRT, 0x60, d2->fd);
	mu_assert_notnull(all, "convert_all file->virt filtered by d2");
	mu_assert_eq(rz_pvector_len(all), 1, "single match for d2");
	mu_assert_eq(((RzIOAddrConv *)rz_pvector_at(all, 0))->addr, 0x2020, "d2 VA");
	rz_pvector_free(all);

	// Clearing phys_addr removes it from phys lookup (and tests virt/file -> phys on a map without phys_addr)
	rz_io_map_clear_phys_addr(m2);
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_PHYS, RZ_IO_ADDR_TYPE_VIRT, 0x50000, -1, &out), "cleared phys_addr not matched");
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x2020, -1, &out), "map without phys_addr fails virt->phys");
	all = rz_io_addr_convert_all(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x2020, -1);
	mu_assert_notnull(all, "convert_all without phys_addr");
	mu_assert_eq(rz_pvector_len(all), 0, "empty result when map has no phys_addr");
	rz_pvector_free(all);

	// Multi-fd and multi-offset non-duplicate FILE results at same VA
	RzIOMap *m2_ov = rz_io_map_add(io, d2->fd, RZ_PERM_R, 0x10, 0x1000, 0x40);
	mu_assert_notnull(m2_ov, "overlay map on d2 at VA 0x1000");
	RzIOMap *m1_ov = rz_io_map_add(io, d1->fd, RZ_PERM_R, 0x80, 0x1000, 0x40);
	mu_assert_notnull(m1_ov, "overlay map on d1 at VA 0x1000 with different delta");
	all = rz_io_addr_convert_all(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_FILE, 0x1010, -1);
	mu_assert_notnull(all, "convert_all virt->file across overlapping maps");
	mu_assert_eq(rz_pvector_len(all), 3, "distinct (fd, offset) results preserved");
	rz_pvector_free(all);

	// Overflow guards in phys and file target types, plus invalid type enum
	RzIOMap *m_ovf = rz_io_map_add(io, d2->fd, RZ_PERM_R, UT64_MAX - 0x4, 0x4000, 0x20);
	mu_assert_notnull(m_ovf, "overflow test map");
	rz_io_map_set_phys_addr(m_ovf, UT64_MAX - 0x4, 0, NULL);
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x4010, -1, &out), "phys_addr addition overflow rejected");
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_FILE, 0x4010, -1, &out), "file delta addition overflow rejected");
	mu_assert_false(rz_io_addr_convert(io, (RzIOAddrType)99, RZ_IO_ADDR_TYPE_VIRT, 0x1000, -1, &out), "invalid source type rejected");
	mu_assert_false(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, (RzIOAddrType)99, 0x1000, -1, &out), "invalid target type rejected");

	// rz_io_map_eq and rz_io_map_exists field mismatch checks
	mu_assert_true(rz_io_map_eq(m1, m1), "rz_io_map_eq self equality");
	RzIOMap fake = *m1;
	mu_assert_true(rz_io_map_eq(m1, &fake), "rz_io_map_eq equal copy");
	fake.phys_addr = (RzIOPhysAddr){ 0 };
	mu_assert_false(rz_io_map_eq(m1, &fake), "rz_io_map_eq mismatching phys_addr");
	mu_assert_false(rz_io_map_exists(io, &fake), "mismatching phys_addr");
	fake = *m1;
	fake.perm = RZ_PERM_W;
	mu_assert_false(rz_io_map_exists(io, &fake), "mismatching perm");
	fake = *m1;
	fake.delta = 0x999;
	mu_assert_false(rz_io_map_exists(io, &fake), "mismatching delta");
	fake = *m1;
	fake.itv.addr = 0xdead;
	mu_assert_false(rz_io_map_exists(io, &fake), "mismatching itv");
	fake = *m1;
	fake.name = "other";
	mu_assert_false(rz_io_map_exists(io, &fake), "mismatching name");
	fake = *m1;
	fake.user = (void *)0x1;
	mu_assert_false(rz_io_map_exists(io, &fake), "mismatching user");

	// Wrap-around split via remap preserves and offsets phys_addr on low half
	RzIOMap *mw = rz_io_map_add(io, d1->fd, RZ_PERM_R, 0, 0x9000, 0x20);
	mu_assert_notnull(mw, "wrap map");
	rz_io_map_set_phys_addr(mw, 0xa0000, 0x4, "wrap");
	mu_assert_true(rz_io_map_remap(io, mw->id, UT64_MAX - 0xf), "remap across UT64_MAX");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x4, -1, &out), "wrapped low half virt->phys");
	mu_assert_eq(out, 0xa0014, "wrapped phys offset matches first_size + 4");

	// Wrap-around split via resize preserves and offsets phys_addr on low half
	RzIOMap *mr = rz_io_map_add(io, d1->fd, RZ_PERM_R, 0, UT64_MAX - 0x7, 0x4);
	mu_assert_notnull(mr, "resize wrap map");
	rz_io_map_set_phys_addr(mr, 0xb0000, 0x1, "resize");
	mu_assert_true(rz_io_map_resize(io, mr->id, 0x20), "resize across UT64_MAX");
	mu_assert_true(rz_io_addr_convert(io, RZ_IO_ADDR_TYPE_VIRT, RZ_IO_ADDR_TYPE_PHYS, 0x3, -1, &out), "resized low half virt->phys");
	mu_assert_eq(out, 0xb000b, "resized phys offset matches first_size + 3");

	rz_io_close_all(io);
	rz_io_free(io);
	mu_end;
}

bool all_tests(void) {
	mu_run_test(test_rz_io_read_at_mapped);
	mu_run_test(test_rz_io_nread_at);
	mu_run_test(test_rz_io_cache);
	mu_run_test(test_rz_io_mapsplit);
	mu_run_test(test_rz_io_mapsplit2);
	mu_run_test(test_rz_io_mapsplit3);
	mu_run_test(test_rz_io_maps_vector);
	mu_run_test(test_rz_io_pcache);
	mu_run_test(test_rz_io_desc_exchange);
	mu_run_test(test_rz_io_priority);
	mu_run_test(test_rz_io_priority2);
	mu_run_test(test_va_malloc_zero);
	mu_run_test(test_rz_io_default);
	mu_run_test(test_rz_io_event_desc_close);
	mu_run_test(test_rz_io_map_del);
	mu_run_test(test_rz_io_map_del_for_fd);
	mu_run_test(test_rz_io_map_del_on_close);
	mu_run_test(test_rz_io_map_del_on_close_all);
	mu_run_test(test_rz_io_boundaries);
	mu_run_test(test_rz_io_phys_addr_api);
	mu_run_test(test_rz_io_addr_convert);
	return tests_passed != tests_run;
}

mu_main(all_tests)
