#!/usr/bin/env python3
"""n31_hfs  Epure-Python HFS+ (case-sensitive HFSX) image builder + reader.

Windows-port replacement for the macOS-only pipeline (hdiutil newfs_hfs /
ditto / enableJournal). Layout constants were derived empirically from
Apple's iPod2,1 4.2.1 rootfs DMG (038-0014-002.dmg) and cross-checked
against hfs_fix_owners.py (which is proven to boot on real devices):

  Volume header @ byte 1024:
    +0  'H+'/'HX'   +2 version(5)   +4 attributes
    +40 blockSize  +44 totalBlocks  +48 freeBlocks  +52 nextAllocation
    +64 nextCatalog
  Fork table (80-byte HFSPlusForkData, ext0 {u32 start,u32 count} @ +16):
    +112 allocationFile  +192 extentsFile  +272 catalogFile  +352 fileWrapper
    +432 badFile
  Catalog leaf key:  {keyLen u16 (excludes self), parentCNID u32,
                      nameLen u16, name UTF-16BE}
  Catalog data @ key+2+keyLen (even-aligned):
    +0 type u16 (1=folder 2=file 4=fileThread 8=folderThread 0xA0=link)
    +2 flags u16   +4 valence/reserved u32   +8 CNID u32 (folder/file)
    +12..+27 dates (create, modify, access, backup; Mac epoch)
    +32 ownerID  +36 groupID  +40 permissions(mode)  +44 specialData
    file: +92 dataFork logical u64, +104 ext0 {start,count}, +112 ext1, ...
    link: +8 linkID u32, +12 pathLen u16, +14 path UTF-16BE
  B-tree header node (node 0):
    +8 kind  +10 numRecords  +32 nodeSize  +34 maxKeyLength  +36 totalNodes
    +40 leafRecords  +44 firstLeaf  +48 lastLeaf  +16 depth  +18 rootNode
Journaling is intentionally omitted: XNU mounts without a journal.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field

BLOCK = 4096
NODE = 4096
MAXKEY = 0x204
MAC_EPOCH_ADJ = 2082758400  # unix -> mac seconds

F_ALLOC = 112  # noqa: F401  (volume-header fork offsets)
F_EXTENTS = 192
F_CATALOG = 272
F_FILEWRAP = 352
F_BAD = 432
FORKDATA = 80

# xnu bsd/hfs/hfs_format.h: kHFSPlusFolderRecord=1 kHFSPlusFileRecord=2
# kHFSPlusFolderThreadRecord=3 kHFSPlusFileThreadRecord=4 (iOS4-era values;
# modern 0x0101/0x0200 values would make this kernel reject every record).
T_FOLDER, T_FILE, T_FILETHREAD, T_FOLDERTHREAD, T_LINK = 1, 2, 4, 3, 0xA0

# Root records exactly as Apple's iOS 4 rootfs (cat_idlookup in
# hfs_catalog.c:484 requires a thread at key (2,"") whose data carries
# (parentID=1, volumeName); the root folder record then lives at key
# (1, volumeName) — verified byte-for-byte against Apple's Jasper8C148.N72OS.
VOLNAME = "Jasper8C148.N72OS"


def macdate(unix_ts: int) -> int:
    return max(0, int(unix_ts) + MAC_EPOCH_ADJ) if unix_ts else 0


@dataclass
class _Node:
    kind: int = 0
    depth: int = 0
    records: list = field(default_factory=list)  # (key_bytes, data_bytes)


def _pack_node(node: _Node, node_size: int = NODE, header_rec: bytes = b"") -> bytes:
    """Serialize a B*tree node byte-exact to Apple's format.

    xnu hfs_endian.c:178 iterates numRecords+1 table entries (srcOffs must be
    strictly decreasing): record r's offset lives at nodeSize-2*(r+1) and an
    extra freeSpace entry at nodeSize-2*(numRecords+1). Records pack UPWARD
    in key order from just past the descriptor (+header record); rec0 (the
    header record on header nodes) sits at node 14, exactly as in Apple's
    reference images.
    """
    n = len(node.records)
    data_start = 14 + len(header_rec)
    table_top = node_size - 2 * (n + 1)
    buf = bytearray(node_size)
    buf[8] = node.kind
    buf[9] = node.depth
    struct.pack_into(">H", buf, 10, n)
    if header_rec:
        # xnu BTNodeDescriptor: fLink@0 bLink@4 kind@8 height@9 numRec@10
        # reserved@12; BTHeaderRec starts at node+14 (treeDepth@14, rootNode@16,
        # leafRecords@20, firstLeaf@24, lastLeaf@28, nodeSize@32, maxKey@34,
        # totalNodes@36, freeNodes@40).
        buf[14:14 + len(header_rec)] = header_rec
    off = data_start
    for r, (key, data) in enumerate(node.records):
        end = off + len(key) + len(data)
        if end > table_top:
            raise ValueError("B*tree node overflow")
        buf[off:off + len(key)] = key
        buf[off + len(key):end] = data
        struct.pack_into(">H", buf, node_size - 2 * (r + 1), off)
        off = end
    # freeSpace entry = bottom of the free gap = end of the last record
    # (the highest-address record); for an empty node that is table_top.
    struct.pack_into(">H", buf, table_top, off)
    return bytes(buf)


def _first_key(packed_node: bytes, index: bool = False) -> bytes:
    """First (smallest) key of a node, WITHOUT the u16 keyLength prefix.

    HFS+ index-record keys omit the keyLength field; leaf records carry it.
    Record 0 sits at the highest address (offs[0] @ nodeSize-2); its end is
    offs[1] (@ nodeSize-4) or the offset-table top for single-record nodes.
    """
    off = struct.unpack_from(">H", packed_node, NODE - 2)[0]
    if index:
        # Index records carry the u16 keyLength prefix in this xnu
        # (hfs_endian.c:512-532 reads it for index nodes too). Record 1's
        # offset (@NODE-4) bounds record 0; for single-record nodes that same
        # slot holds the freeSpace entry = same bound.
        end = struct.unpack_from(">H", packed_node, NODE - 4)[0]
        return packed_node[off + 2:end - 4]
    klen = struct.unpack_from(">H", packed_node, off)[0]
    return packed_node[off + 2:off + 2 + klen]


class HFSPlusWriter:
    """Build a case-sensitive HFS+ (HFSX) image with contiguous-extent files."""

    def __init__(self, path, size_bytes, label="N31iOS4", block=BLOCK):
        self.path = path
        self.size = size_bytes
        self.block = block
        self.label = label
        self.total_blocks = size_bytes // block
        self.next_cnid = 6  # 2=root 3=fileWrapper 4=folderWrapper 5=bootX
        self.nodes_used: list[tuple[int, int]] = []  # (start, count) reserved
        self.entries: dict[str, dict] = {
            "": {"type": T_FOLDER, "cnid": 2, "uid": 0, "gid": 0,
                 "mode": 0o40755, "mtime": 0, "valence": 0},
            "fileWrapper": {"type": T_FILE, "cnid": 3, "uid": 0, "gid": 0,
                            "mode": 0o100640, "mtime": 0, "data": b""},
            "folderWrapper": {"type": T_FOLDER, "cnid": 4, "uid": 0, "gid": 0,
                              "mode": 0o40755, "mtime": 0, "valence": 0},
        }
        self.threads: list[tuple[int, str, int]] = [
            (3, "fileWrapper", 2), (4, "folderWrapper", 2),
        ]
        self._cursor = 8  # bitmap starts at block 1; data from block 8
        self._alloc_bitmap_blocks = 0
        # Two nodes: the header node plus one empty leaf.  A header-only tree
        # (treeDepth 0, rootNode 0, firstLeaf 0) is not a B-tree xnu can open,
        # and that is what failed the root mount: rootvp stayed NULL, so every
        # absolute path - /sbin/launchd included - looked up as ENOENT.
        self._extents_blocks = 2
        self._catalog_blocks = 0

    # -- allocation ------------------------------------------------------
    def _reserve(self, blocks):
        if blocks * self.block + self._cursor * self.block > self.size:
            raise OSError(f"image full: need {blocks} blocks")
        start = self._cursor
        self._cursor += blocks
        self.nodes_used.append((start, blocks))
        return start

    # -- tree ------------------------------------------------------------
    @staticmethod
    def _key(parent, name):
        n = name.encode("utf-16-be")
        return struct.pack(">HIH", 4 + 2 + len(n), parent, len(n) // 2) + n

    def _folder_data(self, e):
        d = bytearray(160)
        dt = macdate(e.get("mtime", 0))
        struct.pack_into(">HHIIIIIIIII", d, 0, T_FOLDER, 0x10, e["valence"], e["cnid"],
                         dt, dt, dt, dt, 0, e["uid"], e["gid"])
        struct.pack_into(">HH", d, 40, e["mode"] & 0o7777, 0)
        return bytes(d)

    @staticmethod
    def _bsd_perms(mode, special=0):
        """Split POSIX mode into HFSPlusBSDInfo permissions(u16)+specialFold(u16):
        chr/blk devices live in specialFold (kHFSCharDevFlag=0x20, block=0x40)."""
        kind = mode & 0o170000
        if kind == 0o20000:
            special |= 0x20
        elif kind == 0o60000:
            special |= 0x40
        elif kind == 0o120000:
            return mode & 0xFFFF, special  # inline symlink: keep S_IFLNK
        return mode & 0o7777, special

    def _file_data(self, e):
        d = bytearray(248)  # HFSPlusCatalogFile is 248 bytes on disk
        dt = macdate(e.get("mtime", 0))
        size = len(e["data"]) if e["data"] is not None else e.get("size", 0)
        struct.pack_into(">HHIIIIIIIII", d, 0, T_FILE, 0x10, 0, e["cnid"],
                         dt, dt, dt, dt, 0, e["uid"], e["gid"])
        perm, special = self._bsd_perms(e["mode"], e.get("special", 0))
        struct.pack_into(">HH", d, 40, perm, special)
        struct.pack_into(">Q", d, 88, size)
        for i, (s, c) in enumerate(e.get("extents", [])[:8]):
            struct.pack_into(">II", d, 104 + 8 * i, s, c)
        # HFSPlusForkData: logicalSize @88, clumpSize @96, totalBlocks @100,
        # extents @104.  Writing the block count to @96 (clumpSize) left
        # totalBlocks=0; XNU clamps cf_size to totalBlocks*blockSize in
        # hfs_catalog.c, so every file looked empty and execve(init) failed
        # with ENOENT.  Apple's images use clumpSize=0.
        struct.pack_into(">I", d, 96, 0)
        struct.pack_into(">I", d, 100, (size + self.block - 1) // self.block)
        return bytes(d)

    def _thread_data(self, parent, name):
        n = name.encode("utf-16-be")
        d = bytearray(8 + 4 + 2 + len(n))
        d[0:2] = struct.pack(">H", T_FILETHREAD)
        struct.pack_into(">I", d, 4, parent)
        struct.pack_into(">H", d, 8, len(n) // 2)
        d[10:10 + len(n)] = n
        return bytes(d)

    def _folder_thread_data(self, parent, name):
        n = name.encode("utf-16-be")
        d = bytearray(16)
        d[0:2] = struct.pack(">H", T_FOLDERTHREAD)
        struct.pack_into(">I", d, 4, parent)
        struct.pack_into(">H", d, 8, len(n) // 2)
        d[10:10 + len(n)] = n
        return bytes(d[:10 + len(n)])

    def _link_data(self, e):
        n = e["target"].encode("utf-16-be")
        d = bytearray(14 + len(n))
        struct.pack_into(">HHI", d, 0, T_LINK, 0, e["cnid"])
        struct.pack_into(">H", d, 8, len(n) // 2)
        d[10:10 + len(n)] = n
        return bytes(d[:10 + len(n)])

    # -- public API ------------------------------------------------------
    def mkdir(self, path, mode=0o40755, uid=0, gid=0, mtime=0, exist_ok=True):
        path = path.strip("/")
        if path in self.entries:
            return self.entries[path]["cnid"]
        self._ensure_parent(path)
        cnid = self.next_cnid
        self.next_cnid += 1
        self.entries[path] = {"type": T_FOLDER, "cnid": cnid, "uid": uid, "gid": gid,
                              "mode": mode, "mtime": mtime, "valence": 0}
        parent, name = path.rsplit("/", 1) if "/" in path else ("", path)
        self.entries[parent]["valence"] += 1
        self.threads.append((cnid, name, self.entries[parent]["cnid"]))
        return cnid

    def add_file(self, path, data, mode=0o100644, uid=0, gid=0, mtime=0):
        """data: bytes, or a Path to a file on disk (streamed at finalize)."""
        path = path.strip("/")
        self._ensure_parent(path)
        cnid = self.next_cnid
        self.next_cnid += 1
        from pathlib import Path as _P
        if isinstance(data, _P) or isinstance(data, str) and not isinstance(data, bytes):
            src = _P(data)
            size = src.stat().st_size
            payload = None
        else:
            src = None
            size = len(data)
            payload = data
        blocks = max(1, (size + self.block - 1) // self.block)
        start = self._reserve(blocks)
        self.entries[path] = {"type": T_FILE, "cnid": cnid, "uid": uid, "gid": gid,
                              "mode": mode, "mtime": mtime, "data": payload,
                              "src": src, "size": size,
                              "extents": [(start, blocks)]}
        parent, name = path.rsplit("/", 1) if "/" in path else ("", path)
        self.entries[parent]["valence"] += 1
        self.threads.append((cnid, name, self.entries[parent]["cnid"]))
        return cnid

    def add_symlink(self, path, target, uid=0, gid=0, mtime=0):
        """Apple iOS 4 native form: S_IFLNK file record with target as data."""
        path = path.strip("/")
        self._ensure_parent(path)
        cnid = self.next_cnid
        self.next_cnid += 1
        data = target.encode("utf-8")
        blocks = max(1, (len(data) + self.block - 1) // self.block)
        start = self._reserve(blocks)
        self.entries[path] = {"type": T_FILE, "cnid": cnid, "uid": uid, "gid": gid,
                              "mode": 0o120777, "mtime": mtime, "data": data,
                              "src": None, "size": len(data),
                              "extents": [(start, blocks)]}
        parent, name = path.rsplit("/", 1) if "/" in path else ("", path)
        self.entries[parent]["valence"] += 1
        self.threads.append((cnid, name, self.entries[parent]["cnid"]))
        return cnid

    def _ensure_parent(self, path):
        parent = path.rsplit("/", 1)[0] if "/" in path else ""
        if parent and parent not in self.entries:
            self.mkdir(parent)

    # -- finalize --------------------------------------------------------
    def _all_records(self):
        self.entries_by_cid = {e["cnid"]: e for e in self.entries.values()}
        records = []
        for path, e in self.entries.items():
            parent, name = (path.rsplit("/", 1) if "/" in path else ("", path))
            if path == "":  # root folder record: key (1, VOLNAME), Apple-exact
                parent_id, name = 1, VOLNAME
            else:
                parent_id = self.entries[parent]["cnid"]
            if e["type"] == T_FOLDER:
                rec = (self._key(parent_id, name), self._folder_data(e))
            elif e["type"] == T_FILE:
                rec = (self._key(parent_id, name), self._file_data(e))
            elif e["type"] == T_LINK:
                rec = (self._key(parent_id, name), self._link_data(e))
            records.append(rec)
        # Root thread record: key (2, "") data (3, resv, parentID=1, VOLNAME)
        # (cat_idlookup(2) in hfs_catalog.c:484 searches exactly this).
        nv = VOLNAME.encode("utf-16-be")
        rd = bytearray(10 + len(nv))
        struct.pack_into(">HHI", rd, 0, T_FOLDERTHREAD, 0, 1)
        struct.pack_into(">H", rd, 8, len(nv) // 2)
        rd[10:10 + len(nv)] = nv
        records.append((self._key(2, ""), bytes(rd)))
        for cnid, name, parent in self.threads:
            ttype = T_FOLDERTHREAD if self.entries_by_cid.get(cnid, {}).get("type") == T_FOLDER else T_FILETHREAD
            n = name.encode("utf-16-be")
            d = bytearray(10 + len(n))
            struct.pack_into(">HHI", d, 0, ttype, 0, parent)
            struct.pack_into(">H", d, 8, len(n) // 2)
            d[10:10 + len(n)] = n
            records.append((self._key(cnid, ""), bytes(d)))
        # xnu compares catalog keys with memcmp over the raw stripped key:
        # parentID(4) then nameLength(2) THEN the UTF-16BE name bytes.
        records.sort(key=lambda r: r[0][2:])
        return records

    @staticmethod
    def _pack_level(sep, num_start, height=2):
        """Pack (key, childnum) index records into index nodes (kind=0).

        Returns (packed_nodes, node_nums, next_num).
        """
        out_nodes, out_nums = [], []
        cur = _Node(kind=0, depth=height)
        used = 0
        num_counter = num_start
        for key, child in sep:
            # keyLength prefix on index records too (xnu hfs_endian.c:512)
            rec = (struct.pack(">H", len(key)) + key, b"")
            rec = (rec[0], struct.pack(">I", child))
            need = len(key) + 8
            if used + need + 2 * len(cur.records) > NODE - 16 and cur.records:
                out_nodes.append(_pack_node(cur))
                out_nums.append(num_counter)
                num_counter += 1
                cur, used = _Node(kind=0, depth=height), 0
            cur.records.append(rec)
            used += need
        if cur.records:
            out_nodes.append(_pack_node(cur))
            out_nums.append(num_counter)
            num_counter += 1
        return out_nodes, out_nums, num_counter

    def finalize(self):
        records = self._all_records()
        # leaves
        leaves, leaf_nums = [], []
        cur = _Node(kind=0xFF, depth=1)
        used = 0
        num = 1
        for key, data in records:
            need = len(key) + len(data) + 2
            if used + need + 2 * len(cur.records) > NODE - 16 and cur.records:
                leaves.append(_pack_node(cur))
                leaf_nums.append(num)
                num += 1
                cur, used = _Node(kind=0xFF, depth=1), 0
            cur.records.append((key, data))
            used += need
        if cur.records:
            leaves.append(_pack_node(cur))
            leaf_nums.append(num)
            num += 1
        # index levels; node number == position in catalog fork (header=0,
        # leaves 1..L, then index nodes in creation order)
        all_index_nodes, all_index_nums = [], []
        level_nodes, level_nums = leaves, leaf_nums
        depth = 1
        while len(level_nodes) > 1:
            sep = [(_first_key(nd, index=depth > 1), n)
                   for nd, n in zip(level_nodes, level_nums)]
            level_nodes, level_nums, num = self._pack_level(sep, num, depth + 1)
            all_index_nodes += level_nodes
            all_index_nums += level_nums
            depth += 1
        root_node = level_nums[0] if level_nums else leaf_nums[0]
        catalog_blocks = 1 + len(leaves) + len(all_index_nodes)
        self._catalog_blocks = catalog_blocks
        cat_start = self._reserve(catalog_blocks)
        bitmap_blocks = max(1, (self.total_blocks + 8 * self.block - 1) // (8 * self.block))
        self._alloc_bitmap_blocks = bitmap_blocks
        alloc_start = self._reserve(bitmap_blocks)
        ext_start = self._reserve(self._extents_blocks)

        # catalog header node: xnu BTHeaderRec absolute offsets
        # treeDepth@14 rootNode@20?? no: @16 leafRecords@20 firstLeaf@24
        # lastLeaf@28 nodeSize@32 maxKey@34 totalNodes@36 freeNodes@40
        chdr = bytearray(256)
        struct.pack_into(">HIIIIHHII", chdr, 14,
                         depth, root_node, len(records), leaf_nums[0], leaf_nums[-1],
                         NODE, 516, catalog_blocks, 0)
        chdr[51] = 0xBC                      # keyCompareType: case-sensitive
        struct.pack_into(">I", chdr, 52, 6)  # bigKeys | variableIndexKeys
        # Apple header nodes carry 3 reserved records: BTHeaderRec itself,
        # 128 zero bytes, 128 fill bytes (0xFF catalog / 0x80 extents).
        cat_records = [(b"", bytes(chdr[14:120])), (b"", b"\x00" * 128),
                       (b"", b"\xff" * 128)]

        # extents B-tree: header node + one empty leaf (treeDepth 1, root = 1,
        # firstLeaf = lastLeaf = 1, totalNodes 2)
        eh = bytearray(256)
        struct.pack_into(">HIIIIHHII", eh, 14, 1, 1, 0, 1, 1, NODE, 10, 2, 0)
        struct.pack_into(">I", eh, 52, 2)    # bigKeys
        ext_records = [(b"", bytes(eh[14:120])), (b"", b"\x00" * 128),
                       (b"", b"\x80" * 128)]

        with open(self.path, "wb") as f:
            f.truncate(self.size)
            for path, e in self.entries.items():
                if e["type"] != T_FILE or not e.get("extents"):
                    continue
                f.seek(e["extents"][0][0] * self.block)
                if e.get("data"):
                    f.write(e["data"])
                elif e.get("src"):
                    with open(e["src"], "rb") as fs:
                        while True:
                            b = fs.read(1 << 23)
                            if not b:
                                break
                            f.write(b)
            f.seek(cat_start * self.block)
            f.write(_pack_node(_Node(kind=1, depth=0, records=cat_records)))
            for nd in leaves:
                f.write(nd)
            for nd in all_index_nodes:
                f.write(nd)
            f.seek(ext_start * self.block)
            f.write(_pack_node(_Node(kind=1, depth=0, records=ext_records)))
            # node 1: the empty leaf the header points at
            f.write(_pack_node(_Node(kind=0xFF, depth=1)))
            bm = bytearray(bitmap_blocks * self.block)
            for s, c in self.nodes_used:
                for b in range(s, s + c):
                    bm[b // 8] |= 0x80 >> (b % 8)
            bm[0] |= 0x80
            f.seek(alloc_start * self.block)
            f.write(bm)
            used_blocks = sum(c for _, c in self.nodes_used)
            vh = self._volume_header(alloc_start, bitmap_blocks, ext_start,
                                     self._extents_blocks, cat_start, catalog_blocks,
                                     self.total_blocks - used_blocks)
            f.seek(1024)
            f.write(vh)
            f.seek(self.size - 1024)
            f.write(vh)
            f.flush()
        return cat_start

    def _volume_header(self, alloc_start, alloc_cnt, ext_start, ext_cnt,
                       cat_start, cat_cnt, free_blocks):
        vh = bytearray(512)
        vh[0:2] = b"HX"
        struct.pack_into(">H", vh, 2, 5)
        struct.pack_into(">I", vh, 4, 0x80000100)  # HFSX + case-sensitive
        struct.pack_into(">I", vh, 8, 0x31302E30)  # "10.0"
        struct.pack_into(">I", vh, 16, 0)
        struct.pack_into(">I", vh, 32, 0)
        struct.pack_into(">I", vh, 36, NODE)       # extents clump
        struct.pack_into(">I", vh, 40, self.block)
        struct.pack_into(">I", vh, 44, self.total_blocks)
        struct.pack_into(">I", vh, 48, max(0, free_blocks))
        struct.pack_into(">I", vh, 52, self._cursor)  # nextAllocation
        struct.pack_into(">I", vh, 56, self.block)    # rsrcClump
        struct.pack_into(">I", vh, 60, self.block)    # dataClump
        struct.pack_into(">I", vh, 64, self.next_cnid)
        struct.pack_into(">I", vh, 72, 0)             # encALGS
        struct.pack_into(">I", vh, 76, 0)
        for off, (s, c) in ((F_ALLOC, (alloc_start, alloc_cnt)),
                            (F_EXTENTS, (ext_start, ext_cnt)),
                            (F_CATALOG, (cat_start, cat_cnt))):
            struct.pack_into(">QII", vh, off, c * self.block, c * self.block, c)
            struct.pack_into(">II", vh, off + 16, s, c)
        return bytes(vh)


# --------------------------------------------------------------------------
# Minimal reader: walk catalog leaves, yield (parent, name, rec_type, cnid,
# uid, gid, mode, extents)  Eused for verification and BSDInfo fixes.

class HFSPlusReader:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.f.seek(1024)
        vh = self.f.read(512)
        assert vh[:2] in (b"H+", b"HX"), f"not HFS+: {vh[:2]!r}"
        self.block = struct.unpack_from(">I", vh, 40)[0]
        self.cat_size = struct.unpack_from(">Q", vh, F_CATALOG)[0]
        self.extents = [struct.unpack_from(">II", vh, F_CATALOG + 16 + i * 8)
                        for i in range(8)]
        self.extents = [(s, c) for s, c in self.extents if c]

    def catalog(self, with_meta=False):
        self.f.seek(self.extents[0][0] * self.block)
        head = self.f.read(NODE)
        node_size, _, total = struct.unpack_from(">HHI", head, 32)
        data = bytearray()
        for s, c in self.extents:
            self.f.seek(s * self.block)
            data += self.f.read(c * self.block)
        data = data[:self.cat_size]
        for n in range(total):
            base = n * node_size
            if base + 12 > len(data) or data[base + 8] != 0xFF:
                continue
            nrec = struct.unpack_from(">H", data, base + 10)[0]
            for r in range(nrec):
                ro = struct.unpack_from(">H", data, base + node_size - 2 * (r + 1))[0]
                p = base + ro
                klen = struct.unpack_from(">H", data, p)[0]
                parent = struct.unpack_from(">I", data, p + 2)[0]
                nlen = struct.unpack_from(">H", data, p + 6)[0]
                name = data[p + 8:p + 8 + nlen * 2].decode("utf-16-be", "replace")
                d = p + 2 + klen
                if d & 1:
                    d += 1
                rtype = struct.unpack_from(">H", data, d)[0]
                cnid = struct.unpack_from(">I", data, d + 8)[0] if rtype in (T_FOLDER, T_FILE) else 0
                uid = struct.unpack_from(">I", data, d + 32)[0]
                gid = struct.unpack_from(">I", data, d + 36)[0]
                perm = struct.unpack_from(">H", data, d + 40)[0]
                sfold = struct.unpack_from(">H", data, d + 42)[0]
                # reassemble POSIX mode as the kernel does (specialFold holds
                # chr/blk device flags; folder/regular come from record type)
                if rtype == T_FOLDER:
                    mode = 0o40000 | perm
                elif sfold & 0x20:
                    mode = 0o20000 | perm
                elif sfold & 0x40:
                    mode = 0o60000 | perm
                elif (perm & 0xF000) == 0xA000:
                    mode = perm  # iOS4 inline symlink
                else:
                    mode = 0o10000 | perm
                mtime = struct.unpack_from(">I", data, d + 16)[0]
                extents = []
                target = ""
                size = 0
                if rtype == T_FILE:
                    size = struct.unpack_from(">Q", data, d + 88)[0]
                    for i in range(8):
                        s, c = struct.unpack_from(">II", data, d + 104 + 8 * i)
                        if c and c < 0x0FFFFFFF:
                            extents.append((s, c))
                    if (mode & 0xF000) == 0xA000:
                        # Apple iOS 4 inlines symlink target as file data
                        cap = size if 0 < size < 4096 else 4096
                        raw = self.read_file(extents, max_bytes=cap)
                        target = raw.split(b"\x00", 1)[0].decode("utf-8", "replace")
                elif rtype == T_LINK:
                    tl = struct.unpack_from(">H", data, d + 8)[0]
                    target = data[d + 10:d + 10 + tl * 2].decode("utf-16-be", "replace")
                if with_meta:
                    yield (parent, name, rtype, cnid, uid, gid, mode, extents,
                           mtime, target, size)
                else:
                    yield parent, name, rtype, uid, gid, mode, extents

    def walk_all(self):
        """Full-tree walk: yields (path, kind, mode, uid, gid, mtime, extents, target).

        kind in {"d", "f", "l"}. Root yields path "" once.
        """
        dirs = {2: (0, "", 0o40755, 0, 0, 0)}
        children = {}
        entries = []
        for parent, name, rtype, cnid, uid, gid, mode, extents, mtime, target, size in \
                self.catalog(with_meta=True):
            mtime = mtime - MAC_EPOCH_ADJ if mtime and mtime > MAC_EPOCH_ADJ else 0
            if rtype == T_FOLDER:
                dirs[cnid] = (parent, name, mode, uid, gid, mtime)
                children.setdefault(parent, []).append((name, cnid, "d"))
            elif rtype == T_FILE:
                children.setdefault(parent, []).append((name, cnid, "l" if target else "f"))
                entries.append((cnid, parent, name, mode, uid, gid, mtime, extents, target, size))
            elif rtype == T_LINK:
                children.setdefault(parent, []).append((name, cnid, "l"))
                entries.append((0, parent, name, 0o120777, uid, gid, mtime, [], target, 0))
        self._dirs = dirs

        def path_of(parent, name):
            parts = [name]
            seen = set()
            while parent in dirs and parent != 2:
                if parent in seen:
                    return None
                seen.add(parent)
                gp, gn = dirs[parent][0], dirs[parent][1]
                parts.append(gn)
                parent = gp
            if parent != 2:
                return None
            return "/".join(reversed([p for p in parts if p != ""]))

        yield ("", "d", 0o40755, 0, 0, 0, [], "", 0)
        for cnid, parent, name, mode, uid, gid, mtime, extents, target, size in entries:
            path = path_of(parent, name)
            if path is None or path == "":
                continue
            kind = "l" if target else "f"
            yield (path, kind, mode, uid, gid, mtime, extents, target, size)
        for cnid in sorted(dirs):
            if cnid == 2:
                continue
            parent, name, mode, uid, gid, mtime = dirs[cnid]
            path = path_of(parent, name)
            if path is None or path == "":
                continue
            yield (path, "d", mode, uid, gid, mtime, [], "", 0)

    def read_file(self, extents, max_bytes=None):
        out = bytearray()
        for s, c in extents:
            self.f.seek(s * self.block)
            want = c * self.block
            if max_bytes is not None:
                want = min(want, max(0, max_bytes - len(out)))
            if want <= 0:
                break
            out += self.f.read(want)
        return bytes(out)

    def close(self):
        self.f.close()


# --------------------------------------------------------------------------
# Staging: HFS+ image <-> real directory tree (+ JSON sidecar for POSIX
# metadata that NTFS cannot store). This lets the macOS-era
# apply_n31_patches() code run unchanged on Windows.

import json  # noqa: E402
import os  # noqa: E402
import shutil  # noqa: E402

from pathlib import Path  # noqa: E402

_SKIP_NAMES = {".journal", ".journal_info_block", ".fseventsd",
               ".Spotlight-V100", ".Trashes", ".DS_Store", ".file",
               ".VolumeIcon.icns"}
_RESERVED = {"CON", "PRN", "AUX", "NUL"}
_ILLEGAL = set('<>:"/\\|?*')


def _enc_name(name):
    """Reversibly encode a name to be NTFS-safe."""
    out = []
    for ch in name:
        o = ord(ch)
        if ch in _ILLEGAL:
            out.append(f"__c{o:04x}__")
        elif o < 0x20:
            out.append(f"__c{o:04x}__")
        else:
            out.append(ch)
    s = "".join(out)
    if s.endswith((".", " ")):
        s = s.rstrip(". ") + "__t__"
    stem = s.split(".")[0].upper()
    if stem in _RESERVED or (stem.startswith(("COM", "LPT")) and stem[3:].isdigit() and len(stem) == 4):
        s = "__r__" + s
    return s


def _dec_name(name):
    if name.endswith("__t__"):
        name = name[:-5] + "."
    if name.startswith("__r__"):
        name = name[5:]
    import re as _re
    return _re.sub(r"__c([0-9a-f]{4})__", lambda m: chr(int(m.group(1), 16)), name)


def stage_from_hfs(src_hfs, stage_dir, progress_every=8000):
    """Extract every file/dir/symlink of src_hfs into stage_dir + sidecar.

    Returns the meta dict (also written to stage_dir/.n31_meta.json).
    """
    stage_dir = Path(stage_dir)
    stage_dir.mkdir(parents=True, exist_ok=True)
    r = HFSPlusReader(src_hfs)
    meta = {}
    dirs, files = [], []
    n = 0
    for path, kind, mode, uid, gid, mtime, extents, target, size in r.walk_all():
        n += 1
        rel = "/".join(_enc_name(p) for p in path.split("/")) if path else ""
        if path == "":
            meta[rel] = {"k": "d", "m": mode, "u": uid, "g": gid, "t": mtime}
            continue
        base = path.rsplit("/", 1)[-1]
        if base in _SKIP_NAMES or base.startswith(".HFS+") or base.startswith(".journal"):
            continue
        if kind == "d":
            dirs.append((path, rel, mode, uid, gid, mtime))
        elif kind == "l":
            meta[rel] = {"k": "l", "l": target, "u": uid, "g": gid, "t": mtime,
                         "m": mode or 0o120777}
            # placeholder DIRECTORY: NTFS traversal through it just works
            (stage_dir / rel).mkdir(parents=True, exist_ok=True)
        else:
            files.append((path, rel, mode, uid, gid, mtime, extents, size))
    for path, rel, mode, uid, gid, mtime in sorted(dirs, key=lambda d: d[0].count("/")):
        (stage_dir / rel).mkdir(parents=True, exist_ok=True)
        meta[rel] = {"k": "d", "m": mode, "u": uid, "g": gid, "t": mtime}
    for i, (path, rel, mode, uid, gid, mtime, extents, size) in enumerate(files):
        data = r.read_file(extents)
        if size and len(data) > size:
            data = data[:size]
        (stage_dir / rel).parent.mkdir(parents=True, exist_ok=True)
        (stage_dir / rel).write_bytes(data)
        meta[rel] = {"k": "f", "m": mode, "u": uid, "g": gid, "t": mtime}
        if progress_every and i % progress_every == 0:
            print(f"  staged {i + 1}/{len(files)} files...", flush=True)
    r.close()
    (stage_dir / ".n31_meta.json").write_text(json.dumps(meta), encoding="utf-8")
    print(f"  staged {len(files)} files, {len(dirs)} dirs, "
          f"{sum(1 for v in meta.values() if v['k'] == 'l')} symlinks")
    return meta


def resolve_link_path(rel_parts, links):
    """Resolve symlink-placeholder components like a POSIX path walk."""
    out = []
    for part in rel_parts:
        out.append(part)
        v = links.get("/".join(out))
        if v:
            tgt = v["l"]
            if tgt.startswith("/"):
                out = [p for p in tgt.split("/") if p not in ("", ".")]
            else:
                base = out[:-1]
                for t in tgt.split("/"):
                    if t in ("", "."):
                        continue
                    if t == "..":
                        if base:
                            base.pop()
                    else:
                        base.append(t)
                out = base
    return out


def stage_to_hfs(stage_dir, out_path, size_mb, label="N31iOS4", meta=None):
    """Rebuild an HFSX image by walking the live staged tree.

    The directory walk is the source of truth (so patch-time file additions
    and LaunchDaemon pruning are reflected); the sidecar only supplies
    POSIX metadata overrides. Symlinks come from the sidecar (placeholder
    files on disk are skipped).
    """
    stage_dir = Path(stage_dir)
    if meta is None:
        meta_path = stage_dir / ".n31_meta.json"
        meta = json.loads(meta_path.read_text(encoding="utf-8")) if meta_path.is_file() else {}
    links = {k: v for k, v in meta.items() if v.get("k") == "l"}
    w = HFSPlusWriter(out_path, size_mb * 1024 * 1024, label=label)
    n = d = 0
    for root, dnames, fnames in os.walk(stage_dir):
        relroot = Path(root).relative_to(stage_dir).as_posix()
        if relroot == ".":
            relroot = ""
        dnames[:] = sorted(dn for dn in dnames if dn != ".git")
        for dn in dnames:
            rel = f"{relroot}/{dn}" if relroot else dn
            if rel in links:
                continue  # symlink placeholder dir: emitted from sidecar below
            v = meta.get(rel, {})
            packed = "/".join(resolve_link_path(rel.split("/"), links))
            if not packed:
                continue
            w.mkdir(packed, mode=v.get("m", 0o40755), uid=v.get("u", 0),
                    gid=v.get("g", 0), mtime=v.get("t", 0))
            d += 1
        for fn in sorted(fnames):
            rel = f"{relroot}/{fn}" if relroot else fn
            if fn == ".n31_meta.json":
                continue
            v = meta.get(rel, {})
            src = Path(root) / fn
            packed = "/".join(resolve_link_path(rel.split("/"), links))
            if not packed:
                continue
            w.add_file(packed, src, mode=v.get("m", 0o100644), uid=v.get("u", 0),
                       gid=v.get("g", 0), mtime=v.get("t", 0))
            n += 1
            if n % 8000 == 0:
                print(f"  packed {n} files...", flush=True)
    for rel, v in sorted(links.items()):
        w.add_symlink(rel, v["l"], uid=v.get("u", 0), gid=v.get("g", 0),
                      mtime=v.get("t", 0))
    print(f"  packing: {d} dirs, {n} files, {len(links)} symlinks")
    w.finalize()
    (Path(out_path).parent / (Path(out_path).name + ".meta.json")).write_text(
        json.dumps(meta), encoding="utf-8")
    return w
