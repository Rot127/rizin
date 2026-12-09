// SPDX-FileCopyrightText: 2026 RizinOrg <info@rizin.re>
// SPDX-License-Identifier: LGPL-3.0-only

#include <rz_io.h>

/**
 * \brief Release resources owned by \p pa and reset it to an invalid state.
 * \param pa Physical address descriptor to finalize.
 */
RZ_API void rz_io_phys_addr_fini(RZ_NULLABLE RzIOPhysAddr *pa) {
	if (!pa) {
		return;
	}
	RZ_FREE(pa->meta);
	pa->addr = 0;
	pa->flags = 0;
	pa->is_valid = false;
}

/**
 * \brief Deep-copy \p src into \p dst (safe when \p dst == \p src).
 * \param dst Destination physical address descriptor.
 * \param src Source physical address descriptor.
 */
RZ_API void rz_io_phys_addr_copy(RZ_NONNULL RzIOPhysAddr *dst, RZ_NONNULL const RzIOPhysAddr *src) {
	rz_return_if_fail(dst && src);
	if (dst == src) {
		return;
	}
	char *meta = (src->is_valid && src->meta) ? rz_str_dup(src->meta) : NULL;
	free(dst->meta);
	dst->meta = meta;
	dst->addr = src->is_valid ? src->addr : 0;
	dst->flags = src->is_valid ? src->flags : 0;
	dst->is_valid = src->is_valid;
}

/**
 * \brief Set a physical address and optional hardware metadata on \p pa.
 * \param pa Physical address descriptor to populate.
 * \param addr Pure physical byte address.
 * \param flags Optional hardware/MMU attribute flags.
 * \param meta Optional domain/co-processor tag (copied; safe if aliased with \c pa->meta).
 */
RZ_API void rz_io_phys_addr_set(RZ_NONNULL RzIOPhysAddr *pa, ut64 addr, ut64 flags, RZ_NULLABLE const char *meta) {
	rz_return_if_fail(pa);
	char *dup = meta ? rz_str_dup(meta) : NULL;
	free(pa->meta);
	pa->meta = dup;
	pa->addr = addr;
	pa->flags = flags;
	pa->is_valid = true;
}

/**
 * \brief Compare two \c RzIOPhysAddr descriptors for equality.
 * \param a First physical address descriptor.
 * \param b Second physical address descriptor.
 * \return True if both have the same validity and matching fields.
 */
RZ_API bool rz_io_phys_addr_eq(RZ_NONNULL const RzIOPhysAddr *a, RZ_NONNULL const RzIOPhysAddr *b) {
	rz_return_val_if_fail(a && b, false);
	if (a->is_valid != b->is_valid) {
		return false;
	}
	if (!a->is_valid) {
		return true;
	}
	return a->addr == b->addr && a->flags == b->flags && RZ_STR_EQ(a->meta, b->meta);
}

/**
 * \brief Set the hardware/MMU physical address on an \c RzIOMap.
 * \param map Target IO map.
 * \param addr Pure physical byte address corresponding to \c map->itv.addr.
 * \param flags Optional hardware/MMU attribute flags.
 * \param meta Optional domain/co-processor tag.
 */
RZ_API void rz_io_map_set_phys_addr(RZ_NONNULL RzIOMap *map, ut64 addr, ut64 flags, RZ_NULLABLE const char *meta) {
	rz_return_if_fail(map);
	rz_io_phys_addr_set(&map->phys_addr, addr, flags, meta);
}

/**
 * \brief Clear the hardware/MMU physical address on an \c RzIOMap.
 * \param map Target IO map.
 */
RZ_API void rz_io_map_clear_phys_addr(RZ_NONNULL RzIOMap *map) {
	rz_return_if_fail(map);
	rz_io_phys_addr_fini(&map->phys_addr);
}

/**
 * \brief Free an \c RzIOAddrConv result entry.
 * \param conv Conversion entry to free.
 */
RZ_API void rz_io_addr_conv_free(RZ_NULLABLE RzIOAddrConv *conv) {
	if (!conv) {
		return;
	}
	free(conv->map_name);
	free(conv->file);
	free(conv->uri);
	rz_io_phys_addr_fini(&conv->phys_addr);
	free(conv);
}

/**
 * \brief Check whether at least one non-empty map in \p io provides a hardware physical address.
 * \param io RzIO instance.
 * \return True if any mapped region carries a valid physical address.
 */
RZ_API bool rz_io_has_phys_addr(RZ_NONNULL RzIO *io) {
	rz_return_val_if_fail(io, false);
	void **it;
	rz_pvector_foreach (&io->maps, it) {
		const RzIOMap *map = *it;
		if (map->phys_addr.is_valid && rz_itv_size(map->itv) > 0) {
			return true;
		}
	}
	return false;
}

static bool map_has_file_backing(RZ_NONNULL RzIO *io, RZ_NONNULL const RzIOMap *map) {
	const RzIODesc *desc = rz_io_desc_get(io, map->fd);
	if (!desc) {
		return false;
	}
	if (desc->plugin && RZ_STR_EQ(desc->plugin->name, "null")) {
		return false;
	}
	return true;
}

static bool map_offset_in_type(const RzIOMap *map, RzIOAddrType type, ut64 addr, ut64 *out_off) {
	ut64 sz = rz_itv_size(map->itv);
	switch (type) {
	case RZ_IO_ADDR_TYPE_VIRT:
		if (!rz_itv_contain(map->itv, addr)) {
			return false;
		}
		*out_off = addr - map->itv.addr;
		return true;
	case RZ_IO_ADDR_TYPE_PHYS:
		if (!map->phys_addr.is_valid || addr < map->phys_addr.addr || addr - map->phys_addr.addr >= sz) {
			return false;
		}
		*out_off = addr - map->phys_addr.addr;
		return true;
	case RZ_IO_ADDR_TYPE_FILE:
		if (addr < map->delta || addr - map->delta >= sz) {
			return false;
		}
		*out_off = addr - map->delta;
		return true;
	default:
		return false;
	}
}

static bool map_addr_in_type(const RzIOMap *map, RzIOAddrType type, ut64 off, ut64 *out_addr) {
	switch (type) {
	case RZ_IO_ADDR_TYPE_VIRT:
		*out_addr = map->itv.addr + off;
		return true;
	case RZ_IO_ADDR_TYPE_PHYS:
		if (!map->phys_addr.is_valid || UT64_ADD_OVFCHK(map->phys_addr.addr, off)) {
			return false;
		}
		*out_addr = map->phys_addr.addr + off;
		return true;
	case RZ_IO_ADDR_TYPE_FILE:
		if (UT64_ADD_OVFCHK(map->delta, off)) {
			return false;
		}
		*out_addr = map->delta + off;
		return true;
	default:
		return false;
	}
}

static bool map_convert_addr(RZ_NONNULL RzIO *io, RZ_NONNULL const RzIOMap *map, RzIOAddrType from, RzIOAddrType to,
	ut64 addr, int fd, bool needs_file, ut64 *out_off, ut64 *out_dst) {
	if (fd >= 0 && map->fd != fd) {
		return false;
	}
	if (needs_file && !map_has_file_backing(io, map)) {
		return false;
	}
	ut64 off = 0;
	if (!map_offset_in_type(map, from, addr, &off)) {
		return false;
	}
	ut64 dst = 0;
	if (!map_addr_in_type(map, to, off, &dst)) {
		return false;
	}
	*out_off = off;
	*out_dst = dst;
	return true;
}

static bool addr_conv_is_duplicate(
	RZ_NONNULL const RzPVector /*<RzIOAddrConv *>*/ *res, RzIOAddrType to, RZ_NONNULL const RzIOAddrConv *cand) {
	void **it;
	rz_pvector_foreach (res, it) {
		const RzIOAddrConv *prev = *it;
		if (to == RZ_IO_ADDR_TYPE_FILE && prev->fd == cand->fd && prev->addr == cand->addr) {
			return true;
		}
		if (to == RZ_IO_ADDR_TYPE_PHYS && rz_io_phys_addr_eq(&prev->phys_addr, &cand->phys_addr)) {
			return true;
		}
	}
	return false;
}

/**
 * \brief Convert \p addr between virtual, hardware physical, and file offset address types, returning all matches in map-priority order.
 *
 * Zero-fill \c null:// maps are skipped when \p from or \p to is \c RZ_IO_ADDR_TYPE_FILE,
 * while remaining eligible for virtual <-> physical conversions.
 * Duplicate target results produced by virtual aliasing (same file fd+offset for \c FILE,
 * or identical \c RzIOPhysAddr for \c PHYS) are collapsed while preserving highest-priority order.
 *
 * \param io RzIO instance.
 * \param from Source address type.
 * \param to Destination address type.
 * \param addr Input address of \p from type.
 * \param fd Optional file descriptor filter (negative matches all descriptors).
 * \return Owned vector of \c RzIOAddrConv entries (highest-priority map first), or NULL on allocation failure.
 */
RZ_API RZ_OWN RzPVector /*<RzIOAddrConv *>*/ *rz_io_addr_convert_all(
	RZ_NONNULL RzIO *io, RzIOAddrType from, RzIOAddrType to, ut64 addr, int fd) {
	rz_return_val_if_fail(io, NULL);
	RzPVector /*<RzIOAddrConv *>*/ *res = rz_pvector_new((RzPVectorFree)rz_io_addr_conv_free);
	if (!res) {
		return NULL;
	}

	const bool needs_file = (from == RZ_IO_ADDR_TYPE_FILE || to == RZ_IO_ADDR_TYPE_FILE);
	void **it;
	rz_pvector_foreach_prev(&io->maps, it) {
		const RzIOMap *map = *it;
		ut64 off = 0;
		ut64 dst = 0;
		if (!map_convert_addr(io, map, from, to, addr, fd, needs_file, &off, &dst)) {
			continue;
		}

		RzIOAddrConv *conv = RZ_NEW0(RzIOAddrConv);
		if (!conv) {
			rz_pvector_free(res);
			return NULL;
		}
		conv->addr = dst;
		conv->map_id = map->id;
		conv->fd = map->fd;
		if (map->phys_addr.is_valid && !UT64_ADD_OVFCHK(map->phys_addr.addr, off)) {
			rz_io_phys_addr_set(&conv->phys_addr, map->phys_addr.addr + off,
				map->phys_addr.flags, map->phys_addr.meta);
		}
		if (addr_conv_is_duplicate(res, to, conv)) {
			rz_io_addr_conv_free(conv);
			continue;
		}
		conv->map_name = rz_str_dup(map->name);
		const RzIODesc *desc = rz_io_desc_get(io, map->fd);
		if (desc) {
			conv->uri = rz_str_dup(desc->uri);
			conv->file = rz_str_dup(RZ_STR_ISNOTEMPTY(desc->name) ? desc->name : desc->uri);
		}
		rz_pvector_push(res, conv);
	}
	return res;
}

/**
 * \brief Convert \p addr between virtual, hardware physical, and file offset address types using the highest-priority matching map.
 *
 * \param io RzIO instance.
 * \param from Source address type.
 * \param to Destination address type.
 * \param addr Input address of \p from type.
 * \param fd Optional file descriptor filter (negative matches all descriptors).
 * \param out Receives the converted address on success.
 * \return True if a matching mapping was found, false otherwise.
 */
RZ_API bool rz_io_addr_convert(
	RZ_NONNULL RzIO *io, RzIOAddrType from, RzIOAddrType to, ut64 addr, int fd, RZ_OUT RZ_NONNULL ut64 *out) {
	rz_return_val_if_fail(io && out, false);
	const bool needs_file = (from == RZ_IO_ADDR_TYPE_FILE || to == RZ_IO_ADDR_TYPE_FILE);
	void **it;
	rz_pvector_foreach_prev(&io->maps, it) {
		const RzIOMap *map = *it;
		ut64 off = 0;
		ut64 dst = 0;
		if (!map_convert_addr(io, map, from, to, addr, fd, needs_file, &off, &dst)) {
			continue;
		}
		*out = dst;
		return true;
	}
	return false;
}
