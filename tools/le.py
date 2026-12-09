"""Parser for DOS/4GW Linear Executable (LE) files.

Loads the objects at their preferred base addresses and applies every
internal fixup, so the result is a flat 32-bit image plus a list of all
relocation sites (which tell us exactly where code/data pointers live).
"""
import struct
from dataclasses import dataclass, field


@dataclass
class LEObject:
    index: int          # 1-based
    vsize: int
    base: int
    flags: int
    page_index: int     # 1-based
    page_count: int
    data: bytearray = field(default_factory=bytearray)

    @property
    def is_code(self):
        return bool(self.flags & 0x0004)

    @property
    def end(self):
        return self.base + self.vsize


@dataclass
class Fixup:
    src: int            # linear address of the patched bytes
    kind: int           # source type (low nibble)
    target: int         # linear target address (object base + offset)
    target_obj: int     # 1-based; addrmap.py matches fixups by it


class LEFile:
    def __init__(self, path, delta=0):
        self.path = path
        self.delta = delta
        with open(path, 'rb') as f:
            self.raw = f.read()
        raw = self.raw
        self.le_off = struct.unpack_from('<I', raw, 0x3C)[0]
        h = self.le_off
        if raw[h:h + 2] != b'LE':
            raise ValueError('not an LE executable')
        u32 = lambda o: struct.unpack_from('<I', raw, h + o)[0]
        self.num_pages = u32(0x14)
        self.eip_obj = u32(0x18)
        self.eip_off = u32(0x1C)
        self.esp_obj = u32(0x20)
        self.esp_off = u32(0x24)
        self.page_size = u32(0x28)
        self.last_page_size = u32(0x2C)
        self.obj_table = h + u32(0x40)
        self.num_objs = u32(0x44)
        self.page_table = h + u32(0x48)
        self.fixup_page_table = h + u32(0x68)
        self.fixup_record_table = h + u32(0x6C)
        self.num_imports = u32(0x74)
        self.data_pages = u32(0x80)        # file-relative
        self.auto_ds_obj = u32(0x94)
        self.stack_size = u32(0xAC)

        self.objects = []
        for i in range(self.num_objs):
            vsize, base, flags, pidx, pcnt, _ = struct.unpack_from('<6I', raw, self.obj_table + i * 24)
            self.objects.append(LEObject(i + 1, vsize, base + delta, flags, pidx, pcnt))

        self._load_pages()
        self.fixups = []
        self._parse_fixups()
        self._apply_fixups()

    def _page_file_offset(self, page_no):
        return self.data_pages + (page_no - 1) * self.page_size

    def _page_size_of(self, page_no):
        return self.last_page_size if page_no == self.num_pages else self.page_size

    def _load_pages(self):
        raw = self.raw
        # logical page (1-based, global) -> (object, offset within object)
        self.page_owner = {}
        for obj in self.objects:
            obj.data = bytearray(obj.vsize)
            for k in range(obj.page_count):
                logical = obj.page_index + k
                e = raw[self.page_table + (logical - 1) * 4: self.page_table + logical * 4]
                page_no = (e[0] << 16) | (e[1] << 8) | e[2]
                flags = e[3]
                self.page_owner[logical] = (obj, k * self.page_size)
                if flags != 0 or page_no == 0:
                    continue  # zero-filled / invalid page
                size = self._page_size_of(page_no)
                off = self._page_file_offset(page_no)
                dst = k * self.page_size
                chunk = raw[off:off + size]
                n = min(len(chunk), obj.vsize - dst)
                if n > 0:
                    obj.data[dst:dst + n] = chunk[:n]

    def _parse_fixups(self):
        raw = self.raw
        for logical in range(1, self.num_pages + 1):
            start = struct.unpack_from('<I', raw, self.fixup_page_table + (logical - 1) * 4)[0]
            end = struct.unpack_from('<I', raw, self.fixup_page_table + logical * 4)[0]
            if logical not in self.page_owner:
                continue
            obj, page_off = self.page_owner[logical]
            p = self.fixup_record_table + start
            pend = self.fixup_record_table + end
            while p < pend:
                src_type = raw[p]; flags = raw[p + 1]; p += 2
                if src_type & 0x20:
                    count = raw[p]; p += 1
                    srcoffs = None
                else:
                    srcoff = struct.unpack_from('<h', raw, p)[0]; p += 2
                    count = 1
                tt = flags & 3
                if tt != 0:
                    raise NotImplementedError(f'fixup target type {tt} (imports) at page {logical}')
                if flags & 0x40:
                    tobj = struct.unpack_from('<H', raw, p)[0]; p += 2
                else:
                    tobj = raw[p]; p += 1
                kind = src_type & 0x0F
                toff = 0
                if kind != 2:  # 16-bit selector fixups have no offset
                    if flags & 0x10:
                        toff = struct.unpack_from('<I', raw, p)[0]; p += 4
                    else:
                        toff = struct.unpack_from('<H', raw, p)[0]; p += 2
                if src_type & 0x20:
                    srcoffs = []
                    for _ in range(count):
                        srcoffs.append(struct.unpack_from('<h', raw, p)[0]); p += 2
                else:
                    srcoffs = [srcoff]
                tgt_obj = self.objects[tobj - 1]
                for so in srcoffs:
                    src = obj.base + page_off + so
                    self.fixups.append(Fixup(src, kind, tgt_obj.base + toff, tobj))

    def _apply_fixups(self):
        for fx in self.fixups:
            self._apply_one(fx)

    def _apply_one(self, fx):
        obj = self.object_at(fx.src)
        if obj is None:
            return
        off = fx.src - obj.base
        if fx.kind == 7:      # 32-bit offset
            if off + 4 <= obj.vsize:
                struct.pack_into('<I', obj.data, off, fx.target & 0xFFFFFFFF)
        elif fx.kind == 8:    # 32-bit self-relative
            if off + 4 <= obj.vsize:
                struct.pack_into('<I', obj.data, off, (fx.target - (fx.src + 4)) & 0xFFFFFFFF)
        elif fx.kind == 5:    # 16-bit offset
            if off + 2 <= obj.vsize:
                struct.pack_into('<H', obj.data, off, fx.target & 0xFFFF)
        elif fx.kind == 6:    # 16:32 pointer
            if off + 4 <= obj.vsize:
                struct.pack_into('<I', obj.data, off, fx.target & 0xFFFFFFFF)
        # kind 2, a 16-bit selector, keeps its value: the runtime is flat

    def object_at(self, addr):
        for o in self.objects:
            if o.base <= addr < o.base + max(o.vsize, 1):
                return o
        return None
