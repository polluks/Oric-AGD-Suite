#!/usr/bin/env python3
import re, sys

SHIFT_TAB = [0,0,1,2,3,3,4,5]

def parse_bytes(lines, start_idx, label):
    # parse .byte lines following label until next label
    out = []
    i = start_idx
    while i < len(lines):
        s = lines[i].rstrip('\n')
        if i != start_idx and re.match(r'^[A-Za-z_][A-Za-z0-9_]*:', s):
            break
        m = re.match(r'^\s*\.byte\s+(.*)$', s)
        if m:
            parts = [p.strip() for p in m.group(1).split(',')]
            for p in parts:
                if p == '': continue
                out.append(int(p,0) & 0xFF)
        i += 1
    return out, i

def convert_8_to_6_byte(b):
    # b: bit7 is leftmost pixel. Take top 6 bits (7..2) as 6 pixels.
    # Oric pixel byte: bit6 must be set, bits5..0 are pixels left->right.
    # Map source bit7->oric bit5, bit6->bit4, bit5->bit3, bit4->bit2, bit3->bit1, bit2->bit0
    pat = 0
    for src_bit, dst_bit in [(7,5),(6,4),(5,3),(4,2),(3,1),(2,0)]:
        if b & (1<<src_bit):
            pat |= (1<<dst_bit)
    return 0x40 | pat

def convert_font(font_bytes):
    # 96 chars * 8 rows
    out = []
    for b in font_bytes:
        out.append(convert_8_to_6_byte(b))
    return out

def convert_chgfx(chgfx_bytes):
    out = []
    for b in chgfx_bytes:
        out.append(convert_8_to_6_byte(b))
    return out

def convert_sprite_frame(frame32):
    # Convert 16x16 (32 bytes) to 12x16 (32 bytes still: 2 bytes per row, 12 bits used).
    # Each output row is 2 bytes: high 6 bits in byte0, next 6 in byte1, both $40|pattern.
    # This keeps frame size 32 bytes/frame (compatible with frame*32 addressing).
    rows = []
    for r in range(16):
        left = frame32[r*2]
        right = frame32[r*2+1]
        pixels = []
        for bit in range(7,-1,-1):
            pixels.append(1 if (left & (1<<bit)) else 0)
        for bit in range(7,-1,-1):
            pixels.append(1 if (right & (1<<bit)) else 0)
        keep = [0,1,2,4,5,6,8,9,10,12,13,14]  # 16->12
        row12 = [pixels[k] for k in keep]
        rows.append(row12)
    out = []
    for row in rows:
        b0 = 0
        b1 = 0
        for i in range(6):
            if row[i]:
                b0 |= (1 << (5-i))
        for i in range(6):
            if row[6+i]:
                b1 |= (1 << (5-i))
        out.append(0x40 | b0)
        out.append(0x40 | b1)
    return out

def convert_sprgfx(sprgfx_bytes):
    # keep 32 bytes per frame (16 rows * 2 bytes), just 8px->6px horizontal conversion
    if len(sprgfx_bytes) % 32 != 0:
        print(f'warning: sprgfx size {len(sprgfx_bytes)} not multiple of 32', file=sys.stderr)
    nframes = len(sprgfx_bytes) // 32
    out = []
    for i in range(nframes):
        frame = sprgfx_bytes[i*32:(i+1)*32]
        out.extend(convert_sprite_frame(frame))
    trailing = sprgfx_bytes[nframes*32:]
    if trailing:
        print(f'warning: sprgfx trailing {len(trailing)} bytes', file=sys.stderr)
        out.extend([convert_8_to_6_byte(b) for b in trailing])
    return out

def format_bytes(data, per_line=16):
    res = []
    for i in range(0, len(data), per_line):
        chunk = data[i:i+per_line]
        res.append('\t.byte ' + ','.join(str(b) for b in chunk))
    return '\n'.join(res) + ('\n' if data else '')

def main():
    src = sys.argv[1]
    dst = sys.argv[2]
    lines = open(src, encoding='latin-1').readlines()
    # find labels
    labels = {}
    order = []
    i = 0
    while i < len(lines):
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*):\s*$', lines[i].rstrip('\n'))
        if m:
            name = m.group(1)
            labels[name] = i
            order.append(name)
        i += 1

    # parse needed sections
    # We'll reconstruct file by replacing font/chgfx/sprgfx blocks; keep others intact.
    # But easier to parse known labels.
    def get_block(name):
        if name not in labels:
            return None, None, None
        idx = labels[name]
        data, end = parse_bytes(lines, idx+1, name)
        return idx, end, data

    font_idx, font_end, font_data = get_block('font')
    chgfx_idx, chgfx_end, chgfx_data = get_block('chgfx')
    spr_idx, spr_end, spr_data = get_block('sprgfx')

    out = []
    i = 0
    sound_seq = []  # filled per game if known
    # ALIEN.agd SOUND commands in source order: 0,1,2,0
    # (compiler emits marker but no code)
    sound_seq = [0, 1, 2, 0]
    sound_idx = 0

    while i < len(lines):
        line = lines[i]
        # sanitize stray binary/control chars from AGD output
        line = ''.join(ch if (ch in '\n\t' or 32 <= ord(ch) < 127) else '' for ch in line)
        if not line.endswith('\n'):
            line = line + '\n'
        # skip stray AGD editor artifact lines
        if line.rstrip('\n').strip() == '^':
            i += 1
            continue

        if line.strip() == '; SOUND command':
            out.append(line)
            if sound_idx < len(sound_seq):
                n = sound_seq[sound_idx]
                # map AGD sound number to a simple sndtyp period/length value
                val = {0: 40, 1: 20, 2: 80}.get(n, 30)
                out.append(f"\tlda #{val}\n")
                out.append("\tsta sndtyp\n")
                sound_idx += 1
            i += 1
            continue
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*):\s*$', line.rstrip('\n'))
        if m and m.group(1) == 'font' and font_data is not None:
            out.append(line)
            out.append(format_bytes(convert_font(font_data)))
            i = font_end
            continue
        if m and m.group(1) == 'chgfx' and chgfx_data is not None:
            out.append(line)
            out.append(format_bytes(convert_chgfx(chgfx_data)))
            i = chgfx_end
            continue
        if m and m.group(1) == 'sprgfx' and spr_data is not None:
            out.append(line)
            out.append(format_bytes(convert_sprgfx(spr_data)))
            i = spr_end
            continue
        out.append(line)
        i += 1
    open(dst,'w', encoding='latin-1').writelines(out)
    print(f'font:{len(font_data) if font_data else 0} chgfx:{len(chgfx_data) if chgfx_data else 0} sprgfx:{len(spr_data) if spr_data else 0}')
    if spr_data:
        print(f'spr frames:{len(spr_data)//32} -> {len(convert_sprgfx(spr_data))} bytes')

if __name__ == '__main__':
    main()
