// Operations on a TC002 over adb: read and flash the res partition, install and remove bcpd
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package clock drives one TC002 through its adbd: it reads the res partition and the stock update.img,
// flashes res through the stock firmware's own upgrade path and manages the daemon in /data/bcp.
// The flashing steps follow docs/tc002.md ("Flashing res: procedure").
package clock

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"net"
	"net/http"
	"strconv"
	"strings"
	"time"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/adb"
)

const (
	Model        = "Zkswe_SSD21X_SPINOR"
	ResDevice    = "/dev/mtd/mtd3ro"
	TemplatePath = "/mnt/storage/update.img"
	ResSize      = 8 << 20 // mtd3 "res"
	DaemonDir    = "/data/bcp"
	DaemonPath   = DaemonDir + "/bcpd"
	adbPort      = "5555"
	upgradeImage = "/data/update.img"
	persistDir   = "/data/property/persist.zkupgrade.dir"
	ioTimeout    = 30 * time.Second

	connectAttempts   = 3
	connectRetryDelay = 300 * time.Millisecond
)

// Clock is a connected TC002.
type Clock struct {
	IP   string
	conn *adb.Conn
	Log  func(format string, args ...any) // progress messages
}

// Connect opens adb to the clock at ip and checks that it is a TC002. adbd sometimes resets a
// connection that follows shortly after another one was closed (seen during discovery: the port
// probe, then the handshake), so an attempt that fails fast is retried; a timeout is not.
func Connect(ip string) (*Clock, error) {
	var conn *adb.Conn
	var err error
	for attempt := 1; attempt <= connectAttempts; attempt++ {
		if conn, err = adb.Dial(net.JoinHostPort(ip, adbPort), 5*time.Second); err == nil {
			break
		}
		var ne net.Error
		if errors.As(err, &ne) && ne.Timeout() {
			break
		}
		if attempt < connectAttempts {
			time.Sleep(connectRetryDelay)
		}
	}
	if err != nil {
		return nil, err
	}
	conn.IOTimeout = ioTimeout
	if !strings.Contains(conn.Banner, "ro.product.model="+Model+";") {
		conn.Close()
		return nil, fmt.Errorf("%s is not a Ulanzi TC002 (%s)", ip, conn.Banner)
	}
	return &Clock{IP: ip, conn: conn, Log: func(string, ...any) {}}, nil
}

// Close ends the adb connection.
func (k *Clock) Close() error { return k.conn.Close() }

// Firmware returns the stock firmware version ("appVer" of the clock's HTTP API).
func Firmware(ip string) (string, error) {
	client := http.Client{Timeout: 3 * time.Second}
	resp, err := client.Get("http://" + net.JoinHostPort(ip, "80") + "/getBase")
	if err != nil {
		return "", err
	}
	defer resp.Body.Close()
	var base struct {
		AppVer string `json:"appVer"`
	}
	if err := json.NewDecoder(resp.Body).Decode(&base); err != nil {
		return "", err
	}
	if base.AppVer == "" {
		return "", errors.New("no firmware version in /getBase")
	}
	return base.AppVer, nil
}

// run runs a shell command and fails on a non-zero exit status.
func (k *Clock) run(cmd string) (string, error) {
	out, status, err := k.conn.Shell(cmd)
	if err != nil {
		return out, err
	}
	if status != 0 {
		return out, fmt.Errorf("%q failed (%d): %s", cmd, status, strings.TrimSpace(out))
	}
	return out, nil
}

func (k *Clock) getprop(name string) (string, error) {
	out, err := k.run("getprop " + name)
	return strings.TrimSpace(out), err
}

func (k *Clock) exists(path string) (bool, error) {
	mode, _, _, err := k.conn.Stat(path)
	return mode != 0, err
}

func (k *Clock) uptime() (float64, error) {
	out, err := k.run("cat /proc/uptime")
	if err != nil {
		return 0, err
	}
	f := strings.Fields(out)
	if len(f) == 0 {
		return 0, fmt.Errorf("bad /proc/uptime %q", out)
	}
	return strconv.ParseFloat(f[0], 64)
}

// ---- Reading ----

// ReadRes reads the whole res partition.
func (k *Clock) ReadRes() ([]byte, error) {
	var b bytes.Buffer
	if _, err := k.conn.Pull(ResDevice, &b); err != nil {
		return nil, err
	}
	if b.Len() != ResSize {
		return nil, fmt.Errorf("res partition read as %d bytes, expected %d", b.Len(), ResSize)
	}
	return b.Bytes(), nil
}

// ReadTemplate reads the stock update.img the clock keeps for its recovery.
func (k *Clock) ReadTemplate() ([]byte, error) {
	var b bytes.Buffer
	if _, err := k.conn.Pull(TemplatePath, &b); err != nil {
		return nil, err
	}
	return b.Bytes(), nil
}

// HasDaemon tells whether bcpd is installed.
func (k *Clock) HasDaemon() (bool, error) { return k.exists(DaemonPath) }

// ---- Daemon ----

// DaemonVersion returns the version of the installed bcpd, "" if there is none.
func (k *Clock) DaemonVersion() (string, error) {
	has, err := k.HasDaemon()
	if err != nil || !has {
		return "", err
	}
	out, err := k.run(DaemonPath + " --version")
	if err != nil {
		return "unknown", nil
	}
	for _, line := range strings.Split(out, "\n") { // it may log other lines first
		if v, ok := strings.CutPrefix(strings.TrimSpace(line), "bcpd "); ok {
			return v, nil
		}
	}
	return "unknown", nil
}

// InstallDaemon writes bcpd to /data/bcp (settings there are kept) and removes the off switch
// /data/bcp/disable. With start, a running bcpd is replaced by the new one at once.
func (k *Clock) InstallDaemon(bcpd []byte, start bool) error {
	if _, err := k.run("mkdir -p " + DaemonDir); err != nil {
		return err
	}
	if err := k.conn.Push(bytes.NewReader(bcpd), DaemonPath+".new", 0o755, time.Now()); err != nil {
		return err
	}
	if _, size, _, err := k.conn.Stat(DaemonPath + ".new"); err != nil || int(size) != len(bcpd) {
		return fmt.Errorf("bcpd not written completely (%d of %d bytes): %v", size, len(bcpd), err)
	}
	// The running daemon keeps its old file; the new one waits until the old one has stopped.
	if _, err := k.run("chmod 755 " + DaemonPath + ".new && mv " + DaemonPath + ".new " + DaemonPath +
		" && rm -f " + DaemonDir + "/disable"); err != nil {
		return err
	}
	if !start {
		return nil
	}
	_, err := k.run(stopDaemon + "; " + DaemonPath + " --from-bootstrap")
	return err
}

// stopDaemon kills a running bcpd (its pid file may be stale).
const stopDaemon = `if [ -s /tmp/bcpd.pid ]; then p=$(cat /tmp/bcpd.pid); ` +
	`case $(ls -l /proc/$p/exe 2>/dev/null) in *bcpd*) kill $p ;; esac; fi`

// RemoveDaemon stops bcpd and deletes /data/bcp with its settings.
func (k *Clock) RemoveDaemon() error {
	_, err := k.run(stopDaemon + "; rm -rf " + DaemonDir)
	return err
}

// RemoveCustomApp deletes the "bcp" custom app from the stock UI (an empty frame deletes it).
func RemoveCustomApp(ip string) error {
	client := http.Client{Timeout: 5 * time.Second}
	resp, err := client.Post("http://"+net.JoinHostPort(ip, "80")+"/api/custom?name=bcp", "application/json",
		strings.NewReader("{}"))
	if err != nil {
		return err
	}
	resp.Body.Close()
	return nil
}

// ---- Flashing ----

func freeKiB(df string) (int, error) {
	// "Filesystem 1024-blocks Used Available Use% Mounted on" / "mtd:data 8192 804 7388 10% /data"
	lines := strings.Split(strings.TrimSpace(df), "\n")
	f := strings.Fields(lines[len(lines)-1])
	if len(f) < 4 {
		return 0, fmt.Errorf("bad df output %q", df)
	}
	return strconv.Atoi(f[3])
}

// FlashRes writes an update.img holding the squashfs image sq to the res partition through the stock
// upgrade path; the clock reboots. It returns once the clock is back and res reads back as sq. The
// connection is replaced, so k stays usable.
func (k *Clock) FlashRes(img, sq []byte) error {
	if state, _ := k.getprop("sys.zkapp.state"); state != "running" {
		return fmt.Errorf("the stock UI is not running (sys.zkapp.state=%q); not flashing", state)
	}
	for _, p := range []string{"sys.zkupgrade.flag", "sys.zkupgrade.dir"} {
		if v, err := k.getprop(p); err != nil || v != "" {
			return fmt.Errorf("an upgrade is already armed (%s=%q, %v); not flashing", p, v, err)
		}
	}
	df, err := k.run("df /data")
	if err != nil {
		return err
	}
	free, err := freeKiB(df)
	if err != nil {
		return err
	}
	if need := len(img)/1024 + 512; free < need {
		return fmt.Errorf("/data has %d KiB free, the update needs %d KiB", free, need)
	}
	hadPersist, err := k.exists(persistDir)
	if err != nil {
		return err
	}

	k.Log("Copying the update to the clock (%d KB)...", len(img)/1000)
	if err := k.conn.Push(bytes.NewReader(img), upgradeImage, 0o644, time.Now()); err != nil {
		return err
	}
	var back bytes.Buffer
	if _, err := k.conn.Pull(upgradeImage, &back); err != nil {
		return err
	}
	if !bytes.Equal(back.Bytes(), img) {
		k.run("rm -f " + upgradeImage)
		return errors.New("the update read back from the clock differs; nothing flashed")
	}
	up, err := k.uptime()
	if err != nil {
		return err
	}

	k.Log("Flashing; the clock restarts (about a minute, keep it powered)...")
	if err := launchUpgrade(k.run, time.Sleep); err != nil {
		return err
	}
	k.conn.Close()
	if err := k.reconnectAfterReboot(up); err != nil {
		// Not flashed: without the image nothing can be flashed from /data, and the recovery uses the
		// stock image again (sys.* properties end with the next boot).
		disarmUpgrade(k.run)
		return err
	}

	k.Log("Clock is back; cleaning up and checking the result...")
	if _, err := k.run("rm -f " + upgradeImage + " && setprop persist.zkupgrade.dir /mnt/storage"); err != nil {
		return err
	}
	if !hadPersist {
		if _, err := k.run("rm -f " + persistDir); err != nil {
			return err
		}
	}
	res, err := k.ReadRes()
	if err != nil {
		return err
	}
	if !bytes.Equal(res[:len(sq)], sq) {
		return errors.New("the res partition does not read back as the image written")
	}
	for i := 0; i < 30; i++ {
		if s, _ := k.getprop("sys.zkapp.state"); s == "running" {
			return nil
		}
		time.Sleep(time.Second)
	}
	return errors.New("res was written, but the stock UI has not started")
}

// disarmUpgrade undoes what launchUpgrade armed: the image in /data, the flag and the upgrade directory,
// so that no upgrade starts later without the user knowing. Best effort, errors are ignored.
func disarmUpgrade(run func(string) (string, error)) {
	run("rm -f " + upgradeImage + "; setprop sys.zkupgrade.flag ''; setprop sys.zkupgrade.dir ''; " +
		"setprop persist.zkupgrade.dir /mnt/storage")
}

// launchUpgrade arms the stock upgrade and restarts the stock UI, which then flashes /data/update.img. When a
// step fails before the UI runs the upgrade, everything is disarmed and the stock UI is started again, so the
// clock is left as it was. run executes a shell command on the clock.
func launchUpgrade(run func(string) (string, error), sleep func(time.Duration)) error {
	// Directory first, the flag triggers; both directory properties, as the loader may read either.
	if _, err := run("setprop persist.zkupgrade.dir /data && setprop sys.zkupgrade.dir /data && " +
		"setprop sys.zkupgrade.flag 255"); err != nil {
		disarmUpgrade(run)
		return err
	}
	if _, err := run("setprop ctl.stop zkswe"); err != nil {
		disarmUpgrade(run)
		run("setprop ctl.start zkswe")
		return err
	}
	for i := 0; i < 20; i++ {
		if s, _ := run("getprop init.svc.zkswe"); strings.TrimSpace(s) == "stopped" {
			break
		}
		sleep(500 * time.Millisecond)
	}
	var err error
	for attempt := 0; attempt < 2; attempt++ {
		if _, err = run("setprop ctl.start zkswe"); err == nil {
			return nil
		}
		sleep(time.Second)
	}
	disarmUpgrade(run) // the UI did not start, so no upgrade is running: do not leave one armed
	run("setprop ctl.start zkswe")
	return err
}

// reconnectAfterReboot waits until the clock is back with a smaller uptime than before.
func (k *Clock) reconnectAfterReboot(before float64) error {
	deadline := time.Now().Add(3 * time.Minute)
	for time.Now().Before(deadline) {
		time.Sleep(3 * time.Second)
		conn, err := adb.Dial(net.JoinHostPort(k.IP, adbPort), 3*time.Second)
		if err != nil {
			continue
		}
		conn.IOTimeout = ioTimeout
		k.conn.Close()
		k.conn = conn
		up, err := k.uptime()
		if err == nil && up < before {
			return nil
		}
	}
	return errors.New("the clock did not come back within 3 minutes; see the recovery steps in the instructions")
}
