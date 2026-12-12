// Tests of the parts of the clock operations that need no clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

package clock

import (
	"errors"
	"strings"
	"testing"
	"time"
)

func TestFreeKiB(t *testing.T) {
	df := "Filesystem           1024-blocks    Used Available Use% Mounted on\nmtd:data                  8192       804      7388  10% /data\n"
	if free, err := freeKiB(df); err != nil || free != 7388 {
		t.Fatalf("free %d, %v", free, err)
	}
	if _, err := freeKiB("df: /data: No such file or directory"); err == nil {
		t.Fatal("bad output accepted")
	}
}

// fakeShell records commands; a command containing failOn fails.
type fakeShell struct {
	cmds   []string
	failOn string
}

func (f *fakeShell) run(cmd string) (string, error) {
	f.cmds = append(f.cmds, cmd)
	if f.failOn != "" && strings.Contains(cmd, f.failOn) {
		return "", errors.New("failed")
	}
	if strings.HasPrefix(cmd, "getprop init.svc.zkswe") {
		return "stopped\n", nil
	}
	return "", nil
}

func (f *fakeShell) has(part string) bool {
	for _, c := range f.cmds {
		if strings.Contains(c, part) {
			return true
		}
	}
	return false
}

func TestLaunchUpgradeSuccessLeavesItArmed(t *testing.T) {
	f := &fakeShell{}
	if err := launchUpgrade(f.run, func(time.Duration) {}); err != nil {
		t.Fatal(err)
	}
	if f.has("rm -f " + upgradeImage) {
		t.Fatal("a running upgrade was disarmed")
	}
}

func TestLaunchUpgradeFailureDisarms(t *testing.T) {
	for _, failOn := range []string{"sys.zkupgrade.flag 255", "ctl.stop", "ctl.start"} {
		f := &fakeShell{failOn: failOn}
		if err := launchUpgrade(f.run, func(time.Duration) {}); err == nil {
			t.Fatalf("%s: no error", failOn)
		}
		if !f.has("rm -f "+upgradeImage) || !f.has("persist.zkupgrade.dir /mnt/storage") {
			t.Fatalf("%s: not disarmed: %v", failOn, f.cmds)
		}
	}
}

func TestLaunchUpgradeStartRetried(t *testing.T) {
	calls := 0
	run := func(cmd string) (string, error) {
		if strings.Contains(cmd, "ctl.start") {
			calls++
			if calls == 1 {
				return "", errors.New("busy")
			}
		}
		return "stopped", nil
	}
	if err := launchUpgrade(run, func(time.Duration) {}); err != nil || calls != 2 {
		t.Fatalf("err %v, starts %d", err, calls)
	}
}
