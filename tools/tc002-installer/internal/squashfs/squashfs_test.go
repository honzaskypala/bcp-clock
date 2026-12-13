// Tests of the SquashFS reader and writer: round trips, unsquashfs as a reference, a real res dump
// (c) 2025 Honza Skýpala
// WTFPL license applies

package squashfs

import (
	"bytes"
	"crypto/rand"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

// sampleTree has nested directories, an empty file and a directory, files spanning several blocks,
// incompressible data and enough entries to fill more than one metadata block.
func sampleTree(t *testing.T) *Node {
	t.Helper()
	root := &Node{Dir: true, Perm: 0o755, UID: 1000, GID: 1000, MTime: 1700000000}
	add := func(dir *Node, c *Node) *Node {
		if err := dir.AddChild(c); err != nil {
			t.Fatal(err)
		}
		return c
	}
	etc := add(root, &Node{Name: "etc", Dir: true, Perm: 0o770, UID: 1000, GID: 1000, MTime: 1700000001})
	add(etc, &Node{Name: "EasyUI.cfg", Perm: 0o660, UID: 1000, GID: 1000, MTime: 1700000002,
		Data: []byte(`{"startupLibPath":"/res/lib/libzkgui.so"}` + "\n")})
	add(root, &Node{Name: "empty", Dir: true, Perm: 0o700, UID: 0, GID: 0, MTime: 1})
	add(root, &Node{Name: "zero", Perm: 0o644, MTime: 2})
	random := make([]byte, 300000)
	rand.Read(random)
	add(root, &Node{Name: "random.bin", Perm: 0o600, UID: 1000, GID: 1001, MTime: 3, Data: random})
	text := bytes.Repeat([]byte("BCP clock text that compresses well. "), 20000)
	add(root, &Node{Name: "text.txt", Perm: 0o4755, UID: 1000, GID: 1000, MTime: 4, Data: text})
	many := add(root, &Node{Name: "many", Dir: true, Perm: 0o755, UID: 1000, GID: 1000, MTime: 5})
	for i := 0; i < 600; i++ {
		add(many, &Node{Name: fmt.Sprintf("file-with-a-long-name-%04d.txt", i), Perm: 0o644, UID: 1000, GID: 1000,
			MTime: uint32(i), Data: []byte(fmt.Sprint(i))})
	}
	return root
}

func diffTrees(t *testing.T, a, b *Node) {
	t.Helper()
	list := func(n *Node) map[string]*Node {
		m := map[string]*Node{}
		n.Walk(func(p string, x *Node) { m[p] = x })
		return m
	}
	la, lb := list(a), list(b)
	if len(la) != len(lb) {
		t.Fatalf("node count %d vs %d", len(la), len(lb))
	}
	for p, x := range la {
		y := lb[p]
		if y == nil {
			t.Fatalf("%q missing", p)
		}
		if x.Dir != y.Dir || x.Perm != y.Perm || x.UID != y.UID || x.GID != y.GID || x.MTime != y.MTime {
			t.Fatalf("%q metadata differs: %+v vs %+v", p, *x, *y)
		}
		if !bytes.Equal(x.Data, y.Data) {
			t.Fatalf("%q content differs", p)
		}
	}
}

func TestRoundTrip(t *testing.T) {
	tree := sampleTree(t)
	img, err := Write(tree, WriteOptions{BlockSize: 131072, MkfsTime: 1700000000})
	if err != nil {
		t.Fatal(err)
	}
	if len(img)%4096 != 0 {
		t.Fatalf("image size %d not padded to 4 KiB", len(img))
	}
	back, info, err := Read(bytes.NewReader(img), int64(len(img)))
	if err != nil {
		t.Fatal(err)
	}
	if info.BlockSize != 131072 || info.MkfsTime != 1700000000 {
		t.Fatalf("superblock %+v", *info)
	}
	// what the installer of AWTRIX NG accepts: the duplicates flag, no other than those of the stock image
	// (exportable, duplicates, no xattrs), no xattr table
	if flags := le.Uint16(img[24:]); flags&^0x02C0 != 0 || flags&flagDuplicates == 0 || le.Uint64(img[56:]) != invalidTable {
		t.Errorf("flags %#x", flags)
	}
	diffTrees(t, tree, back)
}

func TestWriteRejectsUnsortedChildren(t *testing.T) {
	root := &Node{Dir: true, Children: []*Node{{Name: "b"}, {Name: "a"}}}
	if _, err := Write(root, WriteOptions{BlockSize: 131072}); err == nil {
		t.Fatal("unsorted directory accepted")
	}
}

// TestUnsquashfs checks the writer against the reference implementation when it is installed.
func TestUnsquashfs(t *testing.T) {
	if _, err := exec.LookPath("unsquashfs"); err != nil {
		t.Skip("unsquashfs not installed")
	}
	tree := sampleTree(t)
	img, err := Write(tree, WriteOptions{BlockSize: 131072, MkfsTime: 1700000000})
	if err != nil {
		t.Fatal(err)
	}
	dir := t.TempDir()
	path := filepath.Join(dir, "img.sqfs")
	if err := os.WriteFile(path, img, 0o644); err != nil {
		t.Fatal(err)
	}
	out, err := exec.Command("unsquashfs", "-lln", "-UTC", path).CombinedOutput()
	if err != nil {
		t.Fatalf("unsquashfs -lln: %v\n%s", err, out)
	}
	// unsquashfs -lln: mode owner size date time path
	listed := map[string]string{}
	for _, line := range strings.Split(string(out), "\n") {
		f := strings.Fields(line)
		if len(f) == 6 && strings.HasPrefix(f[5], "squashfs-root") {
			listed[f[5]] = strings.Join(f[:5], " ")
		}
	}
	for path, want := range map[string]string{
		"squashfs-root/text.txt":   "-rwsr-xr-x 1000/1000 740000 1970-01-01 00:00",
		"squashfs-root/random.bin": "-rw------- 1000/1001 300000 1970-01-01 00:00",
		"squashfs-root/empty":      "drwx------ 0/0 3 1970-01-01 00:00",
		"squashfs-root/zero":       "-rw-r--r-- 0/0 0 1970-01-01 00:00",
	} {
		if listed[path] != want {
			t.Fatalf("%s listed as %q, expected %q", path, listed[path], want)
		}
	}
	if n := len(listed); n != 1+2+2+2+1+600 {
		t.Fatalf("unsquashfs lists %d entries", n)
	}
	extract := filepath.Join(dir, "root")
	if out, err := exec.Command("unsquashfs", "-no-xattrs", "-d", extract, path).CombinedOutput(); err != nil {
		t.Fatalf("unsquashfs: %v\n%s", err, out)
	}
	tree.Walk(func(p string, n *Node) {
		if n.Dir {
			return
		}
		got, err := os.ReadFile(filepath.Join(extract, p))
		if err != nil {
			t.Fatal(err)
		}
		if !bytes.Equal(got, n.Data) {
			t.Fatalf("%s: unsquashfs extracted different content", p)
		}
	})
}

// TestResDump reads a real TC002 res dump (TC002_RES_DUMP=<mtd3 image>), rewrites it and reads it back.
func TestResDump(t *testing.T) {
	path := os.Getenv("TC002_RES_DUMP")
	if path == "" {
		t.Skip("TC002_RES_DUMP not set")
	}
	raw, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	tree, info, err := Read(bytes.NewReader(raw), int64(len(raw)))
	if err != nil {
		t.Fatal(err)
	}
	files, dirs := 0, 0
	tree.Walk(func(_ string, n *Node) {
		if n.Dir {
			dirs++
		} else {
			files++
		}
	})
	t.Logf("dump: %d files, %d dirs, block %d, %d bytes used", files, dirs-1, info.BlockSize, info.BytesUsed)
	img, err := Write(tree, WriteOptions{BlockSize: info.BlockSize, MkfsTime: info.MkfsTime})
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("rewritten: %d bytes", len(img))
	back, _, err := Read(bytes.NewReader(img), int64(len(img)))
	if err != nil {
		t.Fatal(err)
	}
	diffTrees(t, tree, back)
	if out := os.Getenv("TC002_RES_OUT"); out != "" {
		if err := os.WriteFile(out, img, 0o644); err != nil {
			t.Fatal(err)
		}
	}
}

// TestXZKernelCompatible checks what the TC002 kernel's xz decoder (Linux 4.9 lib/xz) needs: CRC32 or no
// check, a single LZMA2 filter and a dictionary no larger than the block size it preallocates.
func TestXZKernelCompatible(t *testing.T) {
	c, err := compress(bytes.Repeat([]byte("hello "), 1000), 131072)
	if err != nil {
		t.Fatal(err)
	}
	if !bytes.HasPrefix(c, []byte{0xFD, '7', 'z', 'X', 'Z', 0}) {
		t.Fatal("no xz magic")
	}
	if c[6] != 0 || c[7] != 0x01 {
		t.Fatalf("stream flags %02x %02x, expected CRC32 (00 01)", c[6], c[7])
	}
	blockHeader := c[12:]
	if blockHeader[1]&0x03 != 0 {
		t.Fatalf("block has %d filters, expected 1", blockHeader[1]&0x03+1)
	}
	if blockHeader[1]&0xC0 != 0 {
		t.Fatal("unexpected optional sizes in the block header; adjust the test")
	}
	if blockHeader[2] != 0x21 || blockHeader[3] != 1 {
		t.Fatalf("filter %02x, expected LZMA2 (21)", blockHeader[2])
	}
	prop := blockHeader[4]
	dict := (2 | uint32(prop)&1) << (prop/2 + 11)
	if dict > 131072 {
		t.Fatalf("dictionary %d bytes, larger than the block size", dict)
	}
}
