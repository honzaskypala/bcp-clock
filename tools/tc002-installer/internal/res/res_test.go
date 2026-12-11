// Tests of the res changes: synthetic trees and, when given, real dumps before and after the bootstrap
// (c) 2025 Honza Skýpala
// WTFPL license applies

package res

import (
	"bytes"
	"os"
	"testing"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/squashfs"
)

func stockTree() *squashfs.Node {
	cfg := `{"baud":"115200","startupLibPath":"/res/lib/libzkgui.so","x":1}`
	return &squashfs.Node{Dir: true, Perm: 0o770, Children: []*squashfs.Node{
		{Name: "etc", Dir: true, Perm: 0o770, Children: []*squashfs.Node{
			{Name: "EasyUI.cfg", Perm: 0o770, UID: 1000, GID: 1000, Data: []byte(cfg)},
		}},
		{Name: "lib", Dir: true, Perm: 0o770, Children: []*squashfs.Node{
			{Name: "libzkgui.so", Perm: 0o770, UID: 1000, GID: 1000, Data: []byte("ui")},
		}},
	}}
}

func TestInstallUninstall(t *testing.T) {
	tree := stockTree()
	if s, _, err := Inspect(tree); err != nil || s != Stock {
		t.Fatalf("stock tree: %v, %v", s, err)
	}
	if err := Install(tree, []byte("boot v1"), 42); err != nil {
		t.Fatal(err)
	}
	s, lib, err := Inspect(tree)
	if err != nil || s != Installed || string(lib) != "boot v1" {
		t.Fatalf("after install: %v %q %v", s, lib, err)
	}
	cfg := tree.Lookup("etc/EasyUI.cfg")
	if string(cfg.Data) != `{"baud":"115200","startupLibPath":"/res/lib/libbcpboot.so","x":1}` || cfg.MTime != 42 {
		t.Fatalf("cfg %q mtime %d", cfg.Data, cfg.MTime)
	}
	boot := tree.Lookup("lib/libbcpboot.so")
	if boot.Perm != 0o770 || boot.UID != 1000 || boot.GID != 1000 {
		t.Fatalf("bootstrap metadata %+v", *boot)
	}
	if err := Install(tree, []byte("boot v2"), 43); err != nil {
		t.Fatal(err)
	}
	if _, lib, _ := Inspect(tree); string(lib) != "boot v2" {
		t.Fatalf("update kept %q", lib)
	}
	if err := Uninstall(tree, 44); err != nil {
		t.Fatal(err)
	}
	if s, _, err := Inspect(tree); err != nil || s != Stock || tree.Lookup("lib/libbcpboot.so") != nil {
		t.Fatalf("after uninstall: %v, %v", s, err)
	}
	if string(tree.Lookup("etc/EasyUI.cfg").Data) != string(stockTree().Lookup("etc/EasyUI.cfg").Data) {
		t.Fatal("cfg not restored")
	}
}

func TestInspectRefusesUnknown(t *testing.T) {
	for name, change := range map[string]func(*squashfs.Node){
		"other library":  func(n *squashfs.Node) { n.Lookup("etc/EasyUI.cfg").Data = []byte(`"startupLibPath":"/res/lib/x.so"`) },
		"no cfg":         func(n *squashfs.Node) { n.Lookup("etc").Children = nil },
		"no stock UI":    func(n *squashfs.Node) { n.Lookup("lib").Children = nil },
		"stray boot lib": func(n *squashfs.Node) { n.Lookup("lib").AddChild(&squashfs.Node{Name: "libbcpboot.so"}) },
	} {
		tree := stockTree()
		change(tree)
		if _, _, err := Inspect(tree); err == nil {
			t.Errorf("%s: accepted", name)
		}
		if err := Install(tree, []byte("x"), 1); err == nil {
			t.Errorf("%s: installed", name)
		}
	}
}

func readDump(t *testing.T, env string) *squashfs.Node {
	t.Helper()
	path := os.Getenv(env)
	if path == "" {
		t.Skip(env + " not set")
	}
	raw, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	tree, _, err := squashfs.Read(bytes.NewReader(raw), int64(len(raw)))
	if err != nil {
		t.Fatal(err)
	}
	return tree
}

func sameContent(t *testing.T, a, b *squashfs.Node) {
	t.Helper()
	paths := map[string]*squashfs.Node{}
	a.Walk(func(p string, n *squashfs.Node) { paths[p] = n })
	count := 0
	b.Walk(func(p string, n *squashfs.Node) {
		count++
		m := paths[p]
		if m == nil || m.Dir != n.Dir || m.Perm != n.Perm || m.UID != n.UID || m.GID != n.GID || !bytes.Equal(m.Data, n.Data) {
			t.Fatalf("%q differs", p)
		}
	})
	if count != len(paths) {
		t.Fatalf("%d vs %d entries", len(paths), count)
	}
}

// TestRealDumps: TC002_RES_DUMP = stock res, TC002_RES_BCP = res with the bootstrap built by
// tools/tc002_build_res.sh from it. Installing that bootstrap into the stock dump must give the same
// content, uninstalling it from the other dump the stock content.
func TestRealDumps(t *testing.T) {
	stock := readDump(t, "TC002_RES_DUMP")
	bcp := readDump(t, "TC002_RES_BCP")
	if s, _, err := Inspect(stock); err != nil || s != Stock {
		t.Fatalf("stock dump: %v, %v", s, err)
	}
	s, boot, err := Inspect(bcp)
	if err != nil || s != Installed {
		t.Fatalf("bcp dump: %v, %v", s, err)
	}
	if err := Install(stock, boot, 1); err != nil {
		t.Fatal(err)
	}
	sameContent(t, stock, bcp)
	if err := Uninstall(bcp, 1); err != nil {
		t.Fatal(err)
	}
	sameContent(t, bcp, readDump(t, "TC002_RES_DUMP"))
}
