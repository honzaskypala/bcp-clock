// Tests of the AWTRIX NG operations against a fake HTTP API
// (c) 2025 Honza Skýpala
// WTFPL license applies

package awtrix

import (
	"errors"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"strings"
	"testing"
	"time"
)

// fake answers like AWTRIX NG with at most one app, the one named BCP.
type fake struct {
	login    bool
	source   string // of the installed app, empty = none
	foreign  bool   // a pushed app named BCP instead of the script
	putError string
}

func (f *fake) ServeHTTP(w http.ResponseWriter, r *http.Request) {
	user, password, _ := r.BasicAuth()
	if f.login && (user != "u" || password != "p") {
		w.Header().Set("WWW-Authenticate", `Basic realm="AWTRIX NG"`)
		w.WriteHeader(http.StatusUnauthorized)
		return
	}
	switch r.Method + " " + r.URL.Path {
	case "GET /api/v1/device":
		io.WriteString(w, `{"version":"1.3.0","boardType":"tc002","scriptingRunning":true,"uid":"x"}`)
	case "GET /api/v1/apps":
		switch {
		case f.foreign:
			io.WriteString(w, `[{"name":"BCP","origin":"pushed"}]`)
		case f.source != "":
			io.WriteString(w, `[{"name":"Time","origin":"builtin"},`+
				`{"name":"BCP","origin":"script","meta":{"name":"BCP Clock","version":"1.2.3"}}]`)
		default:
			io.WriteString(w, `[{"name":"Time","origin":"builtin"}]`)
		}
	case "PUT /api/v1/apps/script/BCP":
		body, _ := io.ReadAll(r.Body)
		f.source = string(body)
		if f.putError != "" {
			io.WriteString(w, `{"ok":true,"name":"BCP","error":{"message":"`+f.putError+`","line":7}}`)
			return
		}
		io.WriteString(w, `{"ok":true,"name":"BCP","error":null}`)
	case "DELETE /api/v1/apps/BCP":
		if f.source == "" {
			w.WriteHeader(http.StatusNotFound)
			io.WriteString(w, `{"error":{"code":"notFound","message":"no app named BCP"}}`)
			return
		}
		f.source = ""
		io.WriteString(w, `{"ok":true}`)
	default:
		w.WriteHeader(http.StatusNotFound)
	}
}

func client(t *testing.T, h http.Handler) *Client {
	s := httptest.NewServer(h)
	t.Cleanup(s.Close)
	return New(strings.TrimPrefix(s.URL, "http://"), 5*time.Second)
}

func TestInstallAndUninstall(t *testing.T) {
	f := &fake{}
	c := client(t, f)
	d, err := c.Device()
	if err != nil || d.Version != "1.3.0" || d.BoardType != BoardTC002 || !d.ScriptingRunning {
		t.Fatalf("device %+v, %v", d, err)
	}
	if app, err := c.App(); err != nil || app.Installed {
		t.Fatalf("app before install %+v, %v", app, err)
	}
	if err := c.Install(AppName, []byte("source")); err != nil || f.source != "source" {
		t.Fatalf("install: %v, uploaded %q", err, f.source)
	}
	if app, err := c.App(); err != nil || !app.Installed || !app.Ours || app.Version != "1.2.3" {
		t.Fatalf("app after install %+v, %v", app, err)
	}
	if err := c.Uninstall(AppName); err != nil || f.source != "" {
		t.Fatalf("uninstall: %v", err)
	}
	if err := c.Uninstall(AppName); err == nil || !strings.Contains(err.Error(), "no app named BCP") {
		t.Errorf("uninstall of nothing: %v", err)
	}
}

func TestForeignApp(t *testing.T) {
	if app, err := client(t, &fake{foreign: true}).App(); err != nil || !app.Installed || app.Ours {
		t.Errorf("app %+v, %v", app, err)
	}
}

func TestScriptError(t *testing.T) {
	err := client(t, &fake{putError: "syntax_error"}).Install(AppName, []byte("x"))
	if err == nil || !strings.Contains(err.Error(), "syntax_error (line 7)") {
		t.Errorf("error %v", err)
	}
}

func TestLogin(t *testing.T) {
	c := client(t, &fake{login: true})
	if _, err := c.Device(); !errors.Is(err, ErrLogin) {
		t.Fatalf("without login: %v", err)
	}
	c.User, c.Password = "u", "p"
	if _, err := c.Device(); err != nil {
		t.Errorf("with login: %v", err)
	}
}

// Other web servers, the stock firmware's among them, are not taken for AWTRIX NG.
func TestNotAwtrix(t *testing.T) {
	handlers := map[string]http.HandlerFunc{
		"not found": func(w http.ResponseWriter, r *http.Request) { http.NotFound(w, r) },
		"html":      func(w http.ResponseWriter, r *http.Request) { io.WriteString(w, "<html></html>") },
		"other JSON": func(w http.ResponseWriter, r *http.Request) {
			io.WriteString(w, `{"code":200,"msg":"ok"}`)
		},
		"other login": func(w http.ResponseWriter, r *http.Request) {
			w.Header().Set("WWW-Authenticate", `Basic realm="router"`)
			w.WriteHeader(http.StatusUnauthorized)
		},
	}
	for name, h := range handlers {
		if _, err := client(t, h).Device(); !errors.Is(err, ErrNotAwtrix) {
			t.Errorf("%s: %v", name, err)
		}
	}
}

// The app of the repository takes the installer's version.
func TestSetVersion(t *testing.T) {
	config, err := os.ReadFile("../../../../devices/tc002/awtrix/bcp-config.ax")
	if err != nil {
		t.Fatal(err)
	}
	if out, err := SetVersion(config, "1.5.0"); err != nil || !strings.Contains(string(out), "\n# @version 1.5.0\n") {
		t.Errorf("config script: %v", err)
	}
	source, err := os.ReadFile("../../../../devices/tc002/awtrix/bcp.ax")
	if err != nil {
		t.Fatal(err)
	}
	out, err := SetVersion(source, "1.5.0")
	if err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(string(out), "\n# @version 1.5.0\n") || !strings.Contains(string(out), "# @name    "+AppTitle+"\n") {
		t.Error("the header does not have the name and version the installer expects")
	}
	if _, err := SetVersion([]byte("no header"), "1"); err == nil {
		t.Error("a source without a version line is accepted")
	}
}
