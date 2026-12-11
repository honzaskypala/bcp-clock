// SquashFS 4.0 reader: whole image into a Node tree
// (c) 2025 Honza Skýpala
// WTFPL license applies

package squashfs

import (
	"encoding/binary"
	"errors"
	"fmt"
	"io"
)

// Info is what the reader learned from the superblock.
type Info struct {
	BlockSize uint32
	MkfsTime  uint32
	BytesUsed uint64
	Inodes    uint32
}

type reader struct {
	r         io.ReaderAt
	size      int64
	blockSize uint32
	inodeTab  uint64
	dirTab    uint64
	ids       []uint32
	fragments []fragment
	meta      map[uint64]metaBlock // decompressed metadata blocks by absolute position
}

type metaBlock struct {
	data []byte
	next uint64 // position of the following block
}

type fragment struct {
	start uint64
	size  uint32
}

var le = binary.LittleEndian

// Read parses a SquashFS 4.0 image of the given size into a tree; the root node has an empty name.
func Read(r io.ReaderAt, size int64) (*Node, *Info, error) {
	sb := make([]byte, superblockSize)
	if _, err := r.ReadAt(sb, 0); err != nil {
		return nil, nil, fmt.Errorf("superblock: %w", err)
	}
	if le.Uint32(sb[0:]) != magic {
		return nil, nil, errors.New("not a squashfs image")
	}
	if major, minor := le.Uint16(sb[28:]), le.Uint16(sb[30:]); major != 4 || minor != 0 {
		return nil, nil, fmt.Errorf("squashfs %d.%d, expected 4.0", major, minor)
	}
	if comp := le.Uint16(sb[20:]); comp != compressionXZ {
		return nil, nil, fmt.Errorf("compression %d, expected xz", comp)
	}
	info := &Info{
		Inodes:    le.Uint32(sb[4:]),
		MkfsTime:  le.Uint32(sb[8:]),
		BlockSize: le.Uint32(sb[12:]),
		BytesUsed: le.Uint64(sb[40:]),
	}
	if info.BlockSize < 4096 || info.BlockSize > 1<<20 || info.BlockSize&(info.BlockSize-1) != 0 {
		return nil, nil, fmt.Errorf("bad block size %d", info.BlockSize)
	}
	if info.BytesUsed > uint64(size) {
		return nil, nil, fmt.Errorf("image claims %d bytes, have %d", info.BytesUsed, size)
	}
	rd := &reader{
		r:         r,
		size:      int64(info.BytesUsed),
		blockSize: info.BlockSize,
		inodeTab:  le.Uint64(sb[64:]),
		dirTab:    le.Uint64(sb[72:]),
		meta:      map[uint64]metaBlock{},
	}
	if xattrs := le.Uint64(sb[56:]); xattrs != invalidTable {
		return nil, nil, errors.New("extended attributes are not supported")
	}
	idCount := int(le.Uint16(sb[26:]))
	idRaw, err := rd.readTable(le.Uint64(sb[48:]), idCount*4)
	if err != nil {
		return nil, nil, fmt.Errorf("id table: %w", err)
	}
	for i := 0; i < idCount; i++ {
		rd.ids = append(rd.ids, le.Uint32(idRaw[i*4:]))
	}
	fragCount := int(le.Uint32(sb[16:]))
	if fragCount > 0 {
		fragRaw, err := rd.readTable(le.Uint64(sb[80:]), fragCount*16)
		if err != nil {
			return nil, nil, fmt.Errorf("fragment table: %w", err)
		}
		for i := 0; i < fragCount; i++ {
			rd.fragments = append(rd.fragments, fragment{le.Uint64(fragRaw[i*16:]), le.Uint32(fragRaw[i*16+8:])})
		}
	}
	root, err := rd.readInode(le.Uint64(sb[32:]), "")
	if err != nil {
		return nil, nil, err
	}
	if !root.Dir {
		return nil, nil, errors.New("root inode is not a directory")
	}
	return root, info, nil
}

// ---- Low-level reads ----

func (rd *reader) readAt(pos uint64, n int) ([]byte, error) {
	if pos+uint64(n) > uint64(rd.size) {
		return nil, fmt.Errorf("read of %d bytes at %d past the end", n, pos)
	}
	b := make([]byte, n)
	_, err := rd.r.ReadAt(b, int64(pos))
	return b, err
}

func (rd *reader) metaBlockAt(pos uint64) (metaBlock, error) {
	if mb, ok := rd.meta[pos]; ok {
		return mb, nil
	}
	hdr, err := rd.readAt(pos, 2)
	if err != nil {
		return metaBlock{}, err
	}
	h := le.Uint16(hdr)
	n := int(h &^ metaUncompBit)
	raw, err := rd.readAt(pos+2, n)
	if err != nil {
		return metaBlock{}, err
	}
	data := raw
	if h&metaUncompBit == 0 {
		if data, err = decompress(raw, metadataSize); err != nil {
			return metaBlock{}, fmt.Errorf("metadata block at %d: %w", pos, err)
		}
	}
	mb := metaBlock{data, pos + 2 + uint64(n)}
	rd.meta[pos] = mb
	return mb, nil
}

// readMeta reads n bytes of metadata starting at offset within the block at pos, crossing blocks as needed.
func (rd *reader) readMeta(pos uint64, offset int, n int) ([]byte, error) {
	out := make([]byte, 0, n)
	for len(out) < n {
		mb, err := rd.metaBlockAt(pos)
		if err != nil {
			return nil, err
		}
		if offset >= len(mb.data) && len(mb.data) > 0 { // the wanted bytes start in a later block
			pos, offset = mb.next, offset-len(mb.data)
			continue
		}
		take := min(n-len(out), len(mb.data)-offset)
		out = append(out, mb.data[offset:offset+take]...)
		pos, offset = mb.next, 0
	}
	return out, nil
}

// readTable reads n bytes of a table stored as metadata blocks listed by the u64 array at start.
func (rd *reader) readTable(start uint64, n int) ([]byte, error) {
	blocks := (n + metadataSize - 1) / metadataSize
	idx, err := rd.readAt(start, blocks*8)
	if err != nil {
		return nil, err
	}
	out := make([]byte, 0, n)
	for i := 0; i < blocks; i++ {
		mb, err := rd.metaBlockAt(le.Uint64(idx[i*8:]))
		if err != nil {
			return nil, err
		}
		out = append(out, mb.data...)
	}
	if len(out) < n {
		return nil, errors.New("table shorter than expected")
	}
	return out[:n], nil
}

func (rd *reader) id(i uint16) (uint32, error) {
	if int(i) >= len(rd.ids) {
		return 0, fmt.Errorf("id index %d out of range", i)
	}
	return rd.ids[i], nil
}

// ---- Inodes ----

func (rd *reader) readInode(ref uint64, name string) (*Node, error) {
	pos, off := rd.inodeTab+ref>>16, int(ref&0xFFFF)
	hdr, err := rd.readMeta(pos, off, 16)
	if err != nil {
		return nil, fmt.Errorf("inode of %q: %w", name, err)
	}
	n := &Node{Name: name, Perm: le.Uint16(hdr[2:]) & 0o7777, MTime: le.Uint32(hdr[8:])}
	if n.UID, err = rd.id(le.Uint16(hdr[4:])); err != nil {
		return nil, err
	}
	if n.GID, err = rd.id(le.Uint16(hdr[6:])); err != nil {
		return nil, err
	}
	// The type-specific body is read together with the header again (blocks are cached).
	switch t := le.Uint16(hdr[0:]); t {
	case typeDir:
		b, err := rd.readMeta(pos, off, 32)
		if err != nil {
			return nil, err
		}
		n.Dir = true
		err = rd.readDir(n, uint64(le.Uint32(b[16:])), int(le.Uint16(b[26:])), int(le.Uint16(b[24:])))
		return n, err
	case typeExtDir:
		b, err := rd.readMeta(pos, off, 40)
		if err != nil {
			return nil, err
		}
		n.Dir = true
		err = rd.readDir(n, uint64(le.Uint32(b[24:])), int(le.Uint16(b[34:])), int(le.Uint32(b[20:])))
		return n, err
	case typeFile:
		b, err := rd.readMeta(pos, off, 32)
		if err != nil {
			return nil, err
		}
		size := uint64(le.Uint32(b[28:]))
		err = rd.readFile(n, pos, off+32, uint64(le.Uint32(b[16:])), le.Uint32(b[20:]), le.Uint32(b[24:]), size)
		return n, err
	case typeExtFile:
		b, err := rd.readMeta(pos, off, 56)
		if err != nil {
			return nil, err
		}
		err = rd.readFile(n, pos, off+56, le.Uint64(b[16:]), le.Uint32(b[44:]), le.Uint32(b[48:]), le.Uint64(b[24:]))
		return n, err
	default:
		return nil, fmt.Errorf("%q: inode type %d is not supported", name, t)
	}
}

func (rd *reader) readFile(n *Node, pos uint64, listOff int, start uint64, frag, fragOff uint32, size uint64) error {
	bs := uint64(rd.blockSize)
	blocks := size / bs
	if frag == invalidFragment && size%bs != 0 {
		blocks++
	}
	// The block list follows the inode body; read it from the inode's metadata position.
	list, err := rd.readMeta(pos, listOff, int(blocks)*4)
	if err != nil {
		return fmt.Errorf("block list of %q: %w", n.Name, err)
	}
	data := make([]byte, 0, size)
	for i := uint64(0); i < blocks; i++ {
		want := min(bs, size-uint64(len(data)))
		sz := le.Uint32(list[i*4:])
		if sz == 0 { // sparse block
			data = append(data, make([]byte, want)...)
			continue
		}
		raw, err := rd.readAt(start, int(sz&^dataUncompBit))
		if err != nil {
			return fmt.Errorf("data of %q: %w", n.Name, err)
		}
		start += uint64(sz &^ dataUncompBit)
		blk := raw
		if sz&dataUncompBit == 0 {
			if blk, err = decompress(raw, int(bs)); err != nil {
				return fmt.Errorf("data of %q: %w", n.Name, err)
			}
		}
		if uint64(len(blk)) != want {
			return fmt.Errorf("data block of %q has %d bytes, expected %d", n.Name, len(blk), want)
		}
		data = append(data, blk...)
	}
	if frag != invalidFragment {
		if int(frag) >= len(rd.fragments) {
			return fmt.Errorf("%q: fragment %d out of range", n.Name, frag)
		}
		f := rd.fragments[frag]
		raw, err := rd.readAt(f.start, int(f.size&^dataUncompBit))
		if err != nil {
			return err
		}
		blk := raw
		if f.size&dataUncompBit == 0 {
			if blk, err = decompress(raw, int(bs)); err != nil {
				return fmt.Errorf("fragment %d: %w", frag, err)
			}
		}
		tail := size - uint64(len(data))
		if uint64(fragOff)+tail > uint64(len(blk)) {
			return fmt.Errorf("%q: tail past the end of fragment %d", n.Name, frag)
		}
		data = append(data, blk[fragOff:uint64(fragOff)+tail]...)
	}
	n.Data = data
	return nil
}

// ---- Directories ----

func (rd *reader) readDir(n *Node, block uint64, offset int, fileSize int) error {
	if fileSize < 3 {
		return fmt.Errorf("directory %q: bad size %d", n.Name, fileSize)
	}
	listing, err := rd.readMeta(rd.dirTab+block, offset, fileSize-3)
	if err != nil {
		return fmt.Errorf("directory %q: %w", n.Name, err)
	}
	for p := 0; p < len(listing); {
		if p+12 > len(listing) {
			return fmt.Errorf("directory %q: truncated header", n.Name)
		}
		count := int(le.Uint32(listing[p:])) + 1
		start := uint64(le.Uint32(listing[p+4:]))
		p += 12
		for i := 0; i < count; i++ {
			if p+8 > len(listing) {
				return fmt.Errorf("directory %q: truncated entry", n.Name)
			}
			off := uint64(le.Uint16(listing[p:]))
			nameLen := int(le.Uint16(listing[p+6:])) + 1
			if p+8+nameLen > len(listing) {
				return fmt.Errorf("directory %q: truncated name", n.Name)
			}
			name := string(listing[p+8 : p+8+nameLen])
			p += 8 + nameLen
			child, err := rd.readInode(start<<16|off, name)
			if err != nil {
				return err
			}
			if err := n.AddChild(child); err != nil {
				return fmt.Errorf("directory %q: %w", n.Name, err)
			}
		}
	}
	return nil
}
