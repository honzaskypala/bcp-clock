// Minimal SquashFS 4.0 reader and writer for the TC002 res image (xz, regular files and directories only)
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package squashfs reads and writes the subset of SquashFS 4.0 that the TC002 res partition uses: xz
// compression, regular files and directories, no extended attributes. The writer compresses with xz and
// a CRC32 check, the only check besides "none" that the TC002 kernel's xz decoder supports.
package squashfs

import (
	"bytes"
	"fmt"
	"io"
	"sort"
	"strings"

	"github.com/ulikunitz/xz"
)

// ---- Tree ----

// Node is a file or a directory with its metadata; directories keep their children sorted by name.
type Node struct {
	Name     string
	Dir      bool
	Perm     uint16 // permission bits incl. setuid/setgid/sticky (12 bits)
	UID, GID uint32
	MTime    uint32
	Data     []byte  // regular files
	Children []*Node // directories
}

// Lookup returns the node at a slash-separated path relative to n, or nil.
func (n *Node) Lookup(path string) *Node {
	cur := n
	for _, part := range strings.Split(strings.Trim(path, "/"), "/") {
		if part == "" {
			continue
		}
		var next *Node
		for _, c := range cur.Children {
			if c.Name == part {
				next = c
				break
			}
		}
		if next == nil {
			return nil
		}
		cur = next
	}
	return cur
}

// AddChild inserts c into the directory n, keeping the children sorted; it fails if the name exists.
func (n *Node) AddChild(c *Node) error {
	if !n.Dir {
		return fmt.Errorf("%s is not a directory", n.Name)
	}
	i := sort.Search(len(n.Children), func(i int) bool { return n.Children[i].Name >= c.Name })
	if i < len(n.Children) && n.Children[i].Name == c.Name {
		return fmt.Errorf("%s already exists", c.Name)
	}
	n.Children = append(n.Children, nil)
	copy(n.Children[i+1:], n.Children[i:])
	n.Children[i] = c
	return nil
}

// Walk calls fn for n and every node below it, parents first, with the path relative to n.
func (n *Node) Walk(fn func(path string, node *Node)) {
	var walk func(string, *Node)
	walk = func(p string, x *Node) {
		fn(p, x)
		for _, c := range x.Children {
			walk(strings.TrimPrefix(p+"/"+c.Name, "/"), c)
		}
	}
	walk("", n)
}

// ---- Format constants ----

const (
	magic           = 0x73717368
	superblockSize  = 96
	compressionXZ   = 4
	metadataSize    = 8192
	metaUncompBit   = 0x8000
	dataUncompBit   = 1 << 24
	invalidFragment = 0xFFFFFFFF
	invalidTable    = ^uint64(0)

	typeDir     = 1
	typeFile    = 2
	typeExtDir  = 8
	typeExtFile = 9

	flagDuplicates   = 0x0040 // duplicate files were looked for; set in the stock image
	flagNoXattrs     = 0x0200
	flagCompressorOp = 0x0400
)

// ---- xz ----

func decompress(src []byte, limit int) ([]byte, error) {
	r, err := xz.NewReader(bytes.NewReader(src))
	if err != nil {
		return nil, err
	}
	out, err := io.ReadAll(io.LimitReader(r, int64(limit)+1))
	if err != nil {
		return nil, err
	}
	if len(out) > limit {
		return nil, fmt.Errorf("block larger than %d bytes", limit)
	}
	return out, nil
}

func compress(src []byte, dictCap int) ([]byte, error) {
	var b bytes.Buffer
	w, err := xz.WriterConfig{DictCap: dictCap, CheckSum: xz.CRC32}.NewWriter(&b)
	if err != nil {
		return nil, err
	}
	if _, err := w.Write(src); err != nil {
		return nil, err
	}
	if err := w.Close(); err != nil {
		return nil, err
	}
	return b.Bytes(), nil
}
