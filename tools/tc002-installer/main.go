// BCP Clock installer for the Ulanzi TC002: finds the clock, installs, updates or removes BCP Clock
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Command tc002-installer installs BCP Clock on a Ulanzi TC002 over the local network. On a clock with the
// stock firmware (adb over WiFi) it adds the bootstrap library to the res partition through the stock
// upgrade path and copies the bcpd daemon to /data/bcp. On a clock with AWTRIX NG it uploads the BCP Clock
// app over the HTTP API of AWTRIX NG. See docs/tc002.md and docs/tc002-install.md.
package main

import (
	"bufio"
	"bytes"
	"debug/elf"
	"embed"
	"errors"
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/awtrix"
	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/clock"
	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/discover"
	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/res"
	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/squashfs"
	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/updateimg"
)

// version is set by tools/tc002_build_installer.sh.
var version = "dev"

// testedFirmware lists the stock firmware versions the installer was tested with.
var testedFirmware = []string{"2.0.4"}

//go:embed payload
var payload embed.FS

var stdin = bufio.NewReader(os.Stdin)

func main() {
	dryRun := flag.Bool("dry-run", false, "prepare and check everything, change nothing on the clock")
	flag.Usage = func() {
		fmt.Fprintf(os.Stderr, "Usage: %s [-dry-run] [clock IP address]\n", filepath.Base(os.Args[0]))
		flag.PrintDefaults()
	}
	flag.Parse()
	fmt.Printf("BCP Clock installer for the Ulanzi TC002, version %s\n\n", version)
	err := run(flag.Arg(0), *dryRun)
	if err != nil {
		fmt.Printf("\nError: %v\n", err)
	}
	fmt.Print("\nPress Enter to close.")
	stdin.ReadString('\n')
	if err != nil {
		os.Exit(1)
	}
}

// ---- Console ----

func ask(prompt string) string {
	fmt.Print(prompt)
	line, _ := stdin.ReadString('\n')
	return strings.TrimSpace(line)
}

func confirm(prompt string) bool {
	answer := strings.ToLower(ask(prompt + " [y/N] "))
	return answer == "y" || answer == "yes"
}

func logf(format string, args ...any) { fmt.Printf("  "+format+"\n", args...) }

// ---- Payload ----

func payloadFile(name string) ([]byte, error) {
	b, err := payload.ReadFile("payload/" + name)
	if err != nil {
		return nil, fmt.Errorf("this installer was built without %s (use tools/tc002_build_installer.sh)", name)
	}
	return b, nil
}

// checkBootLib makes sure the library will load in the stock UI: ARM, and the stock UI library by its
// absolute path as the first dependency (devices/tc002/bootstrap).
func checkBootLib(lib []byte) error {
	f, err := elf.NewFile(bytes.NewReader(lib))
	if err != nil {
		return fmt.Errorf("bootstrap library: %w", err)
	}
	needed, err := f.ImportedLibraries()
	if err != nil {
		return fmt.Errorf("bootstrap library: %w", err)
	}
	if f.Machine != elf.EM_ARM || len(needed) == 0 || needed[0] != "/res/lib/libzkgui.so" {
		return errors.New("the bootstrap library in this installer is not built for the TC002")
	}
	return nil
}

// ---- Steps ----

// rescanDelay is the pause before the second search: adbd of the clock may refuse or reset connections
// for a few seconds.
const rescanDelay = 2 * time.Second

// searchClocks runs the scan, and once more after the delay when it finds no clock.
func searchClocks(scan func() ([]discover.Found, error), delay time.Duration) ([]discover.Found, error) {
	found, err := scan()
	if err != nil || len(found) > 0 {
		return found, err
	}
	fmt.Println("  No clock yet, searching once more...")
	time.Sleep(delay)
	return scan()
}

func chooseClock(ip string) (string, error) {
	if ip != "" {
		return ip, nil
	}
	fmt.Println("Searching the local network for TC002 clocks...")
	hosts, err := discover.Subnets()
	if err != nil {
		return "", err
	}
	found, err := searchClocks(func() ([]discover.Found, error) { return discover.Scan(hosts, nil) }, rescanDelay)
	if errors.Is(err, discover.ErrNoRoute) {
		fmt.Println("  The network cannot be reached. On a Mac, allow \"Local Network\" for this terminal app in")
		fmt.Println("  System Settings > Privacy & Security > Local Network, then start the installer again.")
	} else if err != nil {
		return "", err
	}
	for i, f := range found {
		fmt.Printf("  %d) %s  (%s)\n", i+1, f.IP, describe(f))
	}
	switch {
	case len(found) == 0:
		fmt.Println("  No clock found. Is it switched on and on the same WiFi as this computer?")
		ip = ask("Type the clock's IP address (shown in the Ulanzi app), or press Enter to quit: ")
	case len(found) == 1:
		ip = ask(fmt.Sprintf("Press Enter to use %s, or type another IP address: ", found[0].IP))
		if ip == "" {
			ip = found[0].IP
		}
	default:
		ip = ask("Choose a clock by its number, or type an IP address: ")
		if n, err := strconv.Atoi(ip); err == nil && n >= 1 && n <= len(found) {
			ip = found[n-1].IP
		}
	}
	if ip == "" {
		return "", errors.New("no clock chosen")
	}
	return ip, nil
}

// describe says which firmware a found clock runs.
func describe(f discover.Found) string {
	switch {
	case f.Awtrix && f.Firmware == "":
		return "AWTRIX NG with a web login"
	case f.Awtrix:
		return "AWTRIX NG " + f.Firmware
	case f.Firmware == "":
		return "firmware unknown"
	}
	return "firmware " + f.Firmware
}

func checkFirmware(ip string) error {
	fw, err := clock.Firmware(ip)
	if err != nil {
		return fmt.Errorf("the clock's web interface does not answer: %w", err)
	}
	fmt.Printf("  Firmware %s\n", fw)
	for _, v := range testedFirmware {
		if fw == v {
			return nil
		}
	}
	fmt.Printf("  This installer was tested with firmware %s only. It refuses to change files it does not\n",
		strings.Join(testedFirmware, ", "))
	fmt.Println("  recognise, but a new firmware may behave differently.")
	if !confirm("  Continue anyway?") {
		return errors.New("cancelled")
	}
	return nil
}

// saveBackup keeps the res partition as read from the clock next to the user's other files.
func saveBackup(ip string, raw []byte) (string, error) {
	home, err := os.UserHomeDir()
	if err != nil {
		return "", err
	}
	dir := filepath.Join(home, "BCP Clock TC002 backup")
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return "", err
	}
	name := fmt.Sprintf("res-%s-%s.bin", strings.ReplaceAll(ip, ".", "-"), time.Now().Format("20060102-150405"))
	path := filepath.Join(dir, name)
	return path, os.WriteFile(path, raw, 0o644)
}

func run(ip string, dryRun bool) error {
	bootLib, err := payloadFile("libbcpboot.so")
	if err != nil {
		return err
	}
	if err := checkBootLib(bootLib); err != nil {
		return err
	}
	bcpd, err := payloadFile("bcpd")
	if err != nil {
		return err
	}

	scripts, err := awtrixScripts()
	if err != nil {
		return err
	}

	if ip, err = chooseClock(ip); err != nil {
		return err
	}
	fmt.Printf("\nConnecting to %s...\n", ip)
	// which firmware the clock runs decides how BCP Clock is installed
	a := awtrix.New(ip, awtrixTimeout)
	device, err := awtrixDevice(a)
	if err == nil {
		return runAwtrix(a, ip, device, scripts, dryRun)
	}
	if !errors.Is(err, awtrix.ErrNotAwtrix) {
		return err
	}
	if err := checkFirmware(ip); err != nil {
		return err
	}
	k, err := clock.Connect(ip)
	if err != nil {
		return fmt.Errorf("cannot connect to the clock over adb (port 5555): %w", err)
	}
	defer k.Close()
	k.Log = logf

	fmt.Println("Reading the clock's res partition (8 MB, about 20 s)...")
	raw, err := k.ReadRes()
	if err != nil {
		return err
	}
	tree, info, err := squashfs.Read(bytes.NewReader(raw), int64(len(raw)))
	if err != nil {
		return fmt.Errorf("the res partition is not in the expected format: %w", err)
	}
	state, installedLib, err := res.Inspect(tree)
	if err != nil {
		return fmt.Errorf("the res partition is not what this installer knows: %w", err)
	}
	daemon, err := k.DaemonVersion()
	if err != nil {
		return err
	}
	switch {
	case state == res.Stock && daemon == "":
		fmt.Println("  BCP Clock is not installed.")
	case state == res.Stock:
		fmt.Printf("  BCP Clock %s is installed, but the clock does not start it (a firmware update replaced it).\n", daemon)
	case daemon == "":
		fmt.Println("  The BCP Clock start-up library is installed, the daemon is not.")
	default:
		fmt.Printf("  BCP Clock %s is installed.\n", daemon)
	}

	fmt.Println()
	fmt.Printf("  1) Install or update BCP Clock %s\n", version)
	fmt.Println("  2) Uninstall BCP Clock (its settings are deleted)")
	fmt.Println("  3) Quit")
	choice := ask("Choose: ")
	if choice != "1" && choice != "2" {
		return nil
	}
	install := choice == "1"

	mtime := uint32(time.Now().Unix())
	if install {
		err = res.Install(tree, bootLib, mtime)
	} else {
		err = res.Uninstall(tree, mtime)
	}
	if err != nil {
		return err
	}
	needFlash := (state == res.Stock) == install || (install && !bytes.Equal(installedLib, bootLib))

	var img, sq []byte
	if needFlash {
		fmt.Println("Preparing the new res partition...")
		template, err := k.ReadTemplate()
		if err != nil {
			return fmt.Errorf("reading the clock's own update image: %w", err)
		}
		if sq, err = squashfs.Write(tree, squashfs.WriteOptions{BlockSize: info.BlockSize, MkfsTime: mtime}); err != nil {
			return err
		}
		if len(sq) > clock.ResSize {
			return fmt.Errorf("the new res image has %d bytes, the partition %d", len(sq), clock.ResSize)
		}
		check, _, err := squashfs.Read(bytes.NewReader(sq), int64(len(sq)))
		if err != nil {
			return fmt.Errorf("the new res image does not read back: %w", err)
		}
		if s, _, err := res.Inspect(check); err != nil || (s == res.Installed) != install {
			return fmt.Errorf("the new res image does not read back as expected (%v)", err)
		}
		if img, err = updateimg.Pack(template, sq); err != nil {
			return err
		}
		if _, err := updateimg.Unpack(img); err != nil {
			return fmt.Errorf("the update image does not check out: %w", err)
		}
		logf("res image %d KB, update image %d KB, checked", len(sq)/1000, len(img)/1000)
	}
	if dryRun {
		fmt.Println("\nDry run: everything is prepared and checked; nothing was changed on the clock.")
		return nil
	}

	if needFlash {
		path, err := saveBackup(ip, raw)
		if err != nil {
			return fmt.Errorf("saving the backup of the res partition: %w", err)
		}
		fmt.Printf("  Backup of the current res partition: %s\n", path)
		fmt.Println("\nThe clock's res partition will be rewritten through the clock's own update function; the")
		fmt.Println("clock restarts. Keep it powered and on WiFi until the installer says it is done.")
	}
	if needFlash || !install {
		if !install {
			fmt.Println("\nBCP Clock and its settings will be deleted from the clock.")
		}
		if !confirm("Continue?") {
			return errors.New("cancelled")
		}
	}

	if install {
		fmt.Println("Copying bcpd to the clock...")
		if err := k.InstallDaemon(bcpd, !needFlash); err != nil {
			return err
		}
	}
	if needFlash {
		if err := k.FlashRes(img, sq); err != nil {
			return err
		}
	}
	if !install {
		fmt.Println("Removing bcpd and its settings...")
		if err := k.RemoveDaemon(); err != nil {
			return err
		}
		if err := clock.RemoveCustomApp(ip); err != nil {
			logf("could not remove the BCP app from the clock's app list: %v", err)
		}
		fmt.Println("\nDone: BCP Clock is uninstalled.")
		return nil
	}
	fmt.Printf("\nDone: BCP Clock is installed. Open http://%s:8080 within 5 minutes to set the event,\n", ip)
	fmt.Println("then turn the knob to the BCP app.")
	return nil
}
