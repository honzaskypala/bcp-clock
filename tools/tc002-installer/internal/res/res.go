// Changes of the TC002 res partition: add or remove the BCP bootstrap library and its EasyUI.cfg entry
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package res knows the content of the TC002 res partition (mounted at /res): the stock UI loads the
// library named by startupLibPath in etc/EasyUI.cfg. BCP Clock adds lib/libbcpboot.so and points
// startupLibPath at it; the library loads the stock UI and starts bcpd (devices/tc002/bootstrap).
package res

import (
	"bytes"
	"errors"
	"fmt"
	"strings"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/squashfs"
)

const (
	cfgPath   = "etc/EasyUI.cfg"
	libDir    = "lib"
	bootName  = "libbcpboot.so"
	stockLib  = "libzkgui.so"
	stockLine = `"startupLibPath":"/res/lib/libzkgui.so"`
	bootLine  = `"startupLibPath":"/res/lib/libbcpboot.so"`
)

// State is what a res image holds.
type State int

const (
	Stock     State = iota // the stock UI starts directly
	Installed              // the BCP bootstrap starts the stock UI
)

func (s State) String() string {
	if s == Installed {
		return "BCP bootstrap"
	}
	return "stock"
}

// Inspect tells whether the bootstrap is installed in the tree and returns the installed library.
// An image it does not understand is an error: nothing should be changed then.
func Inspect(root *squashfs.Node) (State, []byte, error) {
	cfg := root.Lookup(cfgPath)
	if cfg == nil || cfg.Dir {
		return 0, nil, errors.New("res has no " + cfgPath)
	}
	lib := root.Lookup(libDir)
	if lib == nil || !lib.Dir || lib.Lookup(stockLib) == nil {
		return 0, nil, errors.New("res has no lib/" + stockLib)
	}
	boot := lib.Lookup(bootName)
	text := string(cfg.Data)
	switch {
	case strings.Count(text, stockLine) == 1 && !strings.Contains(text, bootLine) && boot == nil:
		return Stock, nil, nil
	case strings.Count(text, bootLine) == 1 && !strings.Contains(text, stockLine) && boot != nil && !boot.Dir:
		return Installed, boot.Data, nil
	default:
		return 0, nil, errors.New("unexpected startupLibPath in " + cfgPath + " or lib/" + bootName)
	}
}

// Install adds the bootstrap library to the tree (or replaces an installed one) and points EasyUI.cfg at
// it. Changed files get mtime; new files take mode and owner from the stock UI library.
func Install(root *squashfs.Node, bootLib []byte, mtime uint32) error {
	state, _, err := Inspect(root)
	if err != nil {
		return err
	}
	lib := root.Lookup(libDir)
	if state == Installed {
		boot := lib.Lookup(bootName)
		boot.Data = bytes.Clone(bootLib)
		boot.MTime = mtime
		return nil
	}
	cfg := root.Lookup(cfgPath)
	cfg.Data = []byte(strings.Replace(string(cfg.Data), stockLine, bootLine, 1))
	cfg.MTime = mtime
	stock := lib.Lookup(stockLib)
	boot := &squashfs.Node{Name: bootName, Perm: stock.Perm, UID: stock.UID, GID: stock.GID, MTime: mtime,
		Data: bytes.Clone(bootLib)}
	if err := lib.AddChild(boot); err != nil {
		return fmt.Errorf("lib: %w", err)
	}
	lib.MTime = mtime
	return nil
}

// Uninstall removes the bootstrap library and points EasyUI.cfg at the stock UI again.
func Uninstall(root *squashfs.Node, mtime uint32) error {
	state, _, err := Inspect(root)
	if err != nil {
		return err
	}
	if state == Stock {
		return nil
	}
	cfg := root.Lookup(cfgPath)
	cfg.Data = []byte(strings.Replace(string(cfg.Data), bootLine, stockLine, 1))
	cfg.MTime = mtime
	lib := root.Lookup(libDir)
	kept := lib.Children[:0]
	for _, c := range lib.Children {
		if c.Name != bootName {
			kept = append(kept, c)
		}
	}
	lib.Children = kept
	lib.MTime = mtime
	return nil
}
