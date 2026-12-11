// Read-only test against a real clock (TC002_ADB_ADDR=<ip>:5555): shell, pull, nothing is written
// (c) 2025 Honza Skýpala
// WTFPL license applies

package adb

import (
	"bytes"
	"os"
	"strings"
	"testing"
	"time"
)

func TestDeviceReadOnly(t *testing.T) {
	addr := os.Getenv("TC002_ADB_ADDR")
	if addr == "" {
		t.Skip("TC002_ADB_ADDR not set")
	}
	c, err := Dial(addr, 10*time.Second)
	if err != nil {
		t.Fatal(err)
	}
	defer c.Close()
	t.Logf("banner %q, max data %d", c.Banner, c.maxData)
	out, status, err := c.Shell("getprop ro.product.model")
	if err != nil || status != 0 || strings.TrimSpace(out) != "Zkswe_SSD21X_SPINOR" {
		t.Fatalf("getprop: %q, %d, %v", out, status, err)
	}
	if _, status, err := c.Shell("ls /nonexistent-bcp"); err != nil || status == 0 {
		t.Fatalf("failing command: status %d, %v", status, err)
	}
	var cfg bytes.Buffer
	if _, err := c.Pull("/res/etc/EasyUI.cfg", &cfg); err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(cfg.String(), "startupLibPath") {
		t.Fatalf("EasyUI.cfg: %q", cfg.String())
	}
	if _, err := c.Pull("/nonexistent-bcp", &cfg); err == nil {
		t.Fatal("pull of a missing file succeeded")
	}
	if mode, size, _, err := c.Stat("/res/etc/EasyUI.cfg"); err != nil || mode&0o170000 != 0o100000 || int(size) != cfg.Len() {
		t.Fatalf("stat: mode %o size %d, %v", mode, size, err)
	}
	start := time.Now()
	var res bytes.Buffer
	n, err := c.Pull("/dev/mtd/mtd3ro", &res)
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("mtd3ro: %d bytes in %v", n, time.Since(start))
	if out := os.Getenv("TC002_PULL_OUT"); out != "" {
		os.WriteFile(out, res.Bytes(), 0o644)
	}
}
