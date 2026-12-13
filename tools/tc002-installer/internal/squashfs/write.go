// SquashFS 4.0 writer: Node tree into an image (xz with CRC32, no fragments, no xattrs, no export table)
// (c) 2025 Honza Skýpala
// WTFPL license applies

package squashfs

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"math"
)

// WriteOptions control the image layout.
type WriteOptions struct {
	BlockSize uint32 // data block size and xz dictionary size, a power of two, 4 KiB to 1 MiB
	MkfsTime  uint32 // modification time in the superblock
}

// metaWriter builds a metadata table: 8 KiB blocks, each compressed when that is smaller.
type metaWriter struct {
	out     bytes.Buffer
	pending []byte
}

// ref is the position of the next byte: start of its block in the table and offset in that block.
func (m *metaWriter) ref() (uint32, uint16) {
	return uint32(m.out.Len()), uint16(len(m.pending))
}

func (m *metaWriter) write(p []byte) error {
	m.pending = append(m.pending, p...)
	for len(m.pending) >= metadataSize {
		if err := m.flush(m.pending[:metadataSize]); err != nil {
			return err
		}
		m.pending = m.pending[metadataSize:]
	}
	return nil
}

func (m *metaWriter) finish() error {
	if len(m.pending) == 0 {
		return nil
	}
	err := m.flush(m.pending)
	m.pending = nil
	return err
}

func (m *metaWriter) flush(block []byte) error {
	c, err := compress(block, metadataSize)
	if err != nil {
		return err
	}
	if len(c) < len(block) {
		m.out.Write(binary.LittleEndian.AppendUint16(nil, uint16(len(c))))
		m.out.Write(c)
	} else {
		m.out.Write(binary.LittleEndian.AppendUint16(nil, uint16(len(block))|metaUncompBit))
		m.out.Write(block)
	}
	return nil
}

type writer struct {
	opts    WriteOptions
	data    bytes.Buffer // superblock placeholder + data blocks
	inodes  metaWriter
	dirs    metaWriter
	ids     []uint32
	idIndex map[uint32]uint16
	number  map[*Node]uint32 // inode numbers, assigned children first
	refs    map[*Node]uint64 // inode references (block << 16 | offset)
}

// Write builds an image of the tree; root must be a directory. The result is padded to 4 KiB.
func Write(root *Node, opts WriteOptions) ([]byte, error) {
	bs := opts.BlockSize
	if bs < 4096 || bs > 1<<20 || bs&(bs-1) != 0 {
		return nil, fmt.Errorf("bad block size %d", bs)
	}
	if !root.Dir {
		return nil, errors.New("root is not a directory")
	}
	w := &writer{opts: opts, idIndex: map[uint32]uint16{}, number: map[*Node]uint32{}, refs: map[*Node]uint64{}}
	w.data.Write(make([]byte, superblockSize))
	var count uint32
	var number func(*Node)
	number = func(n *Node) {
		for _, c := range n.Children {
			number(c)
		}
		count++
		w.number[n] = count
	}
	number(root)
	if err := w.writeNode(root, count+1); err != nil {
		return nil, err
	}
	if err := w.inodes.finish(); err != nil {
		return nil, err
	}
	if err := w.dirs.finish(); err != nil {
		return nil, err
	}

	img := w.data.Bytes()
	inodeTab := uint64(len(img))
	img = append(img, w.inodes.out.Bytes()...)
	dirTab := uint64(len(img))
	img = append(img, w.dirs.out.Bytes()...)
	fragTab := uint64(len(img)) // empty: no fragments
	var ids metaWriter
	for _, id := range w.ids {
		if err := ids.write(binary.LittleEndian.AppendUint32(nil, id)); err != nil {
			return nil, err
		}
	}
	if err := ids.finish(); err != nil {
		return nil, err
	}
	idBlocks := uint64(len(img))
	img = append(img, ids.out.Bytes()...)
	idTab := uint64(len(img))
	for p := 0; p < ids.out.Len(); {
		img = binary.LittleEndian.AppendUint64(img, idBlocks+uint64(p))
		p += 2 + int(binary.LittleEndian.Uint16(ids.out.Bytes()[p:])&^metaUncompBit)
	}
	bytesUsed := uint64(len(img))

	sb := img[:superblockSize]
	le.PutUint32(sb[0:], magic)
	le.PutUint32(sb[4:], count)
	le.PutUint32(sb[8:], opts.MkfsTime)
	le.PutUint32(sb[12:], bs)
	le.PutUint32(sb[16:], 0)
	le.PutUint16(sb[20:], compressionXZ)
	le.PutUint16(sb[22:], uint16(log2(bs)))
	// The installer of AWTRIX NG refuses a res without the duplicates flag or with flags the stock image does
	// not use, so "no fragments" (0x10) is not set although there are none.
	le.PutUint16(sb[24:], flagDuplicates|flagNoXattrs)
	le.PutUint16(sb[26:], uint16(len(w.ids)))
	le.PutUint16(sb[28:], 4)
	le.PutUint16(sb[30:], 0)
	le.PutUint64(sb[32:], w.refs[root])
	le.PutUint64(sb[40:], bytesUsed)
	le.PutUint64(sb[48:], idTab)
	le.PutUint64(sb[56:], invalidTable)
	le.PutUint64(sb[64:], inodeTab)
	le.PutUint64(sb[72:], dirTab)
	le.PutUint64(sb[80:], fragTab)
	le.PutUint64(sb[88:], invalidTable)

	if pad := len(img) % 4096; pad != 0 {
		img = append(img, make([]byte, 4096-pad)...)
	}
	return img, nil
}

func log2(v uint32) int {
	n := 0
	for v > 1 {
		v >>= 1
		n++
	}
	return n
}

func (w *writer) id(v uint32) (uint16, error) {
	if i, ok := w.idIndex[v]; ok {
		return i, nil
	}
	if len(w.ids) == math.MaxUint16 {
		return 0, errors.New("too many uids/gids")
	}
	w.ids = append(w.ids, v)
	w.idIndex[v] = uint16(len(w.ids) - 1)
	return w.idIndex[v], nil
}

// writeNode writes the children's inodes, the directory listing and then the node's own inode.
func (w *writer) writeNode(n *Node, parent uint32) error {
	if n.Dir {
		for _, c := range n.Children {
			if err := w.writeNode(c, w.number[n]); err != nil {
				return err
			}
		}
	}
	uid, err := w.id(n.UID)
	if err != nil {
		return err
	}
	gid, err := w.id(n.GID)
	if err != nil {
		return err
	}
	inodeType := uint16(typeFile)
	if n.Dir {
		inodeType = typeDir
	}
	b := make([]byte, 16, 64)
	le.PutUint16(b[0:], inodeType)
	le.PutUint16(b[2:], n.Perm&0o7777)
	le.PutUint16(b[4:], uid)
	le.PutUint16(b[6:], gid)
	le.PutUint32(b[8:], n.MTime)
	le.PutUint32(b[12:], w.number[n])
	if n.Dir {
		block, offset, size, err := w.writeListing(n)
		if err != nil {
			return err
		}
		subdirs := uint32(0)
		for _, c := range n.Children {
			if c.Dir {
				subdirs++
			}
		}
		b = le.AppendUint32(b, block)
		b = le.AppendUint32(b, 2+subdirs)
		b = le.AppendUint16(b, uint16(size))
		b = le.AppendUint16(b, offset)
		b = le.AppendUint32(b, parent)
	} else {
		if uint64(len(n.Data)) > math.MaxUint32 || uint64(w.data.Len()) > math.MaxUint32 {
			return fmt.Errorf("%q: file or image too large", n.Name)
		}
		start := uint32(w.data.Len())
		sizes, err := w.writeData(n.Data)
		if err != nil {
			return fmt.Errorf("%q: %w", n.Name, err)
		}
		b = le.AppendUint32(b, start)
		b = le.AppendUint32(b, invalidFragment)
		b = le.AppendUint32(b, 0)
		b = le.AppendUint32(b, uint32(len(n.Data)))
		for _, s := range sizes {
			b = le.AppendUint32(b, s)
		}
	}
	block, offset := w.inodes.ref()
	w.refs[n] = uint64(block)<<16 | uint64(offset)
	return w.inodes.write(b)
}

// writeData stores a file as whole blocks (the last one partial) and returns the block list.
func (w *writer) writeData(data []byte) ([]uint32, error) {
	bs := int(w.opts.BlockSize)
	var sizes []uint32
	for p := 0; p < len(data); p += bs {
		blk := data[p:min(p+bs, len(data))]
		c, err := compress(blk, bs)
		if err != nil {
			return nil, err
		}
		if len(c) < len(blk) {
			w.data.Write(c)
			sizes = append(sizes, uint32(len(c)))
		} else {
			w.data.Write(blk)
			sizes = append(sizes, uint32(len(blk))|dataUncompBit)
		}
	}
	return sizes, nil
}

// writeListing writes the directory entries of n; it returns where they start and the inode's file size.
func (w *writer) writeListing(n *Node) (uint32, uint16, int, error) {
	for i := 1; i < len(n.Children); i++ {
		if n.Children[i-1].Name >= n.Children[i].Name {
			return 0, 0, 0, fmt.Errorf("directory %q: children not sorted or not unique", n.Name)
		}
	}
	block, offset := w.dirs.ref()
	var listing []byte
	for i := 0; i < len(n.Children); {
		first := w.refs[n.Children[i]]
		base := w.number[n.Children[i]]
		j := i
		for j < len(n.Children) && j-i < 256 {
			c := n.Children[j]
			delta := int64(w.number[c]) - int64(base)
			if w.refs[c]>>16 != first>>16 || delta < math.MinInt16 || delta > math.MaxInt16 {
				break
			}
			j++
		}
		listing = le.AppendUint32(listing, uint32(j-i-1))
		listing = le.AppendUint32(listing, uint32(first>>16))
		listing = le.AppendUint32(listing, base)
		for _, c := range n.Children[i:j] {
			if len(c.Name) == 0 || len(c.Name) > 256 {
				return 0, 0, 0, fmt.Errorf("bad file name %q", c.Name)
			}
			entryType := uint16(typeFile)
			if c.Dir {
				entryType = typeDir
			}
			listing = le.AppendUint16(listing, uint16(w.refs[c]&0xFFFF))
			listing = le.AppendUint16(listing, uint16(int16(int64(w.number[c])-int64(base))))
			listing = le.AppendUint16(listing, entryType)
			listing = le.AppendUint16(listing, uint16(len(c.Name)-1))
			listing = append(listing, c.Name...)
		}
		i = j
	}
	if len(listing)+3 > math.MaxUint16 {
		return 0, 0, 0, fmt.Errorf("directory %q too large", n.Name)
	}
	return block, offset, len(listing) + 3, w.dirs.write(listing)
}
