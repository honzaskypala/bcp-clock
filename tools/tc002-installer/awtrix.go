// The installer on a clock running AWTRIX NG: BCP Clock is one of its apps
// (c) 2025 Honza Skýpala
// WTFPL license applies

package main

import (
	"errors"
	"fmt"
	"strings"
	"time"

	"github.com/honzaskypala/bcp-clock/tools/tc002-installer/internal/awtrix"
)

// testedAwtrix lists the AWTRIX NG versions the app was tested with.
var testedAwtrix = []string{"1.3.0"}

const awtrixTimeout = 30 * time.Second // the clock compiles the app before it answers the upload

// script is one script of BCP Clock on AWTRIX NG.
type script struct {
	name   string // on the clock
	source []byte
}

// awtrixScripts reads the embedded scripts and writes the release version into them.
func awtrixScripts() ([]script, error) {
	var scripts []script
	for _, f := range []struct{ file, name string }{{"bcp.ax", awtrix.AppName}, {"bcp-config.ax", awtrix.ConfigName}} {
		source, err := payloadFile(f.file)
		if err != nil {
			return nil, err
		}
		if source, err = awtrix.SetVersion(source, version); err != nil {
			return nil, err
		}
		scripts = append(scripts, script{f.name, source})
	}
	return scripts, nil
}

// awtrixDevice asks whether the host is an AWTRIX NG, with the web login if it has one.
func awtrixDevice(a *awtrix.Client) (awtrix.Device, error) {
	device, err := a.Device()
	for attempt := 1; errors.Is(err, awtrix.ErrLogin) && attempt <= 3; attempt++ {
		fmt.Println("  AWTRIX NG asks for its web login (web page of the clock, System > Web server).")
		a.User = ask("  User: ")
		a.Password = ask("  Password (shown as you type): ")
		device, err = a.Device()
	}
	return device, err
}

func runAwtrix(a *awtrix.Client, ip string, device awtrix.Device, scripts []script, dryRun bool) error {
	if device.BoardType != awtrix.BoardTC002 {
		return fmt.Errorf("the AWTRIX NG at %s runs on other hardware (%s), BCP Clock needs a TC002", ip, device.BoardType)
	}
	fmt.Printf("  AWTRIX NG %s\n", device.Version)
	tested := false
	for _, v := range testedAwtrix {
		tested = tested || v == device.Version
	}
	if !tested {
		fmt.Printf("  This installer was tested with AWTRIX NG %s only.\n", strings.Join(testedAwtrix, ", "))
		if !confirm("  Continue anyway?") {
			return errors.New("cancelled")
		}
	}
	app, err := a.App()
	if err != nil {
		return err
	}
	switch {
	case !app.Installed:
		fmt.Println("  BCP Clock is not installed.")
	case app.Ours:
		fmt.Printf("  BCP Clock %s is installed.\n", app.Version)
	default:
		fmt.Printf("  Another app named %q is installed.\n", awtrix.AppName)
	}

	fmt.Println()
	fmt.Printf("  1) Install or update BCP Clock %s\n", version)
	fmt.Println("  2) Uninstall BCP Clock (its settings are deleted)")
	fmt.Println("  3) Quit")
	switch ask("Choose: ") {
	case "1":
		if !device.ScriptingRunning {
			return errors.New("scripts are switched off in AWTRIX NG (web page of the clock, System > " +
				"Miscellaneous); switch them on, restart the clock and run the installer again")
		}
		if app.Installed && !app.Ours {
			if !confirm(fmt.Sprintf("Replace the other app named %q?", awtrix.AppName)) {
				return errors.New("cancelled")
			}
		}
		if dryRun {
			fmt.Println("\nDry run: nothing was changed on the clock.")
			return nil
		}
		fmt.Println("Copying the BCP Clock app to the clock...")
		for _, s := range scripts {
			if err := a.Install(s.name, s.source); err != nil {
				return err
			}
		}
		fmt.Printf("\nDone: BCP Clock is installed. Open http://%s and set the event under Apps, BCP Clock.\n", ip)
		fmt.Println("On the clock, hold the knob to use the buttons for BCP Clock; hold the middle button and")
		fmt.Println("choose Scripts, BCP Clock settings to see this address again.")
	case "2":
		if !app.Installed || !app.Ours {
			return errors.New("BCP Clock is not installed")
		}
		if dryRun {
			fmt.Println("\nDry run: nothing was changed on the clock.")
			return nil
		}
		fmt.Println("\nBCP Clock and its settings will be deleted from the clock.")
		if !confirm("Continue?") {
			return errors.New("cancelled")
		}
		for _, s := range scripts {
			// the menu entry may be missing (removed by hand)
			if err := a.Uninstall(s.name); err != nil && s.name == awtrix.AppName {
				return err
			}
		}
		fmt.Println("\nDone: BCP Clock is uninstalled.")
	}
	return nil
}
