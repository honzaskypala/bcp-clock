// Operations on a TC002 running AWTRIX NG: BCP Clock is a script app of it, managed over its HTTP API
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package awtrix installs, updates and removes BCP Clock on a clock running AWTRIX NG
// (devices/tc002/awtrix/bcp.ax), through the HTTP API of AWTRIX NG.
package awtrix

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"regexp"
	"strings"
	"time"
)

const (
	AppName    = "BCP"        // the name of the app on the clock
	ConfigName = "BCP-config" // the menu entry showing where the settings are (bcp-config.ax)
	AppTitle   = "BCP Clock"  // its @name, which tells it from another app of the same name
	BoardTC002 = "tc002"
	realm      = `realm="AWTRIX NG"` // of the login challenge
)

var (
	// ErrNotAwtrix means the host does not answer as AWTRIX NG.
	ErrNotAwtrix = errors.New("not an AWTRIX NG clock")
	// ErrLogin means AWTRIX NG asks for its web login.
	ErrLogin = errors.New("AWTRIX NG asks for its web login")
)

// Client talks to one AWTRIX NG.
type Client struct {
	host           string // host or host:port
	User, Password string // the web login, if AWTRIX NG has it on
	http           http.Client
}

// New returns a client of the AWTRIX NG at host.
func New(host string, timeout time.Duration) *Client {
	return &Client{host: host, http: http.Client{Timeout: timeout}}
}

// Device is what AWTRIX NG says about the clock.
type Device struct {
	Version          string `json:"version"`
	BoardType        string `json:"boardType"`
	ScriptingRunning bool   `json:"scriptingRunning"`
}

// App is the app named AppName on the clock.
type App struct {
	Installed bool
	Ours      bool // it is BCP Clock
	Version   string
}

type apiError struct {
	Message string `json:"message"`
	Line    int    `json:"line"`
}

func (e *apiError) Error() string {
	if e.Line > 0 {
		return fmt.Sprintf("%s (line %d)", e.Message, e.Line)
	}
	return e.Message
}

// call sends one request and decodes the JSON answer into out, if it is not nil.
func (c *Client) call(method, path string, body []byte, out any) error {
	req, err := http.NewRequest(method, "http://"+c.host+path, bytes.NewReader(body))
	if err != nil {
		return err
	}
	if body != nil {
		req.Header.Set("Content-Type", "text/plain; charset=utf-8")
	}
	if c.User != "" {
		req.SetBasicAuth(c.User, c.Password)
	}
	resp, err := c.http.Do(req)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode == http.StatusUnauthorized && strings.Contains(resp.Header.Get("WWW-Authenticate"), realm) {
		return ErrLogin
	}
	answer, err := io.ReadAll(io.LimitReader(resp.Body, 1<<20))
	if err != nil {
		return err
	}
	if resp.StatusCode != http.StatusOK {
		var failed struct {
			Error *apiError `json:"error"`
		}
		if json.Unmarshal(answer, &failed) == nil && failed.Error != nil {
			return fmt.Errorf("AWTRIX NG answered %d: %w", resp.StatusCode, failed.Error)
		}
		return fmt.Errorf("AWTRIX NG answered %d to %s %s", resp.StatusCode, method, path)
	}
	if out == nil {
		return nil
	}
	if err := json.Unmarshal(answer, out); err != nil {
		return fmt.Errorf("answer of %s %s: %w", method, path, err)
	}
	return nil
}

// Device reads the clock's state. ErrNotAwtrix means something else answers, or nothing does.
func (c *Client) Device() (Device, error) {
	var d Device
	if err := c.call(http.MethodGet, "/api/v1/device", nil, &d); err != nil {
		if errors.Is(err, ErrLogin) {
			return d, err
		}
		return d, fmt.Errorf("%w: %v", ErrNotAwtrix, err)
	}
	if d.Version == "" || d.BoardType == "" {
		return d, ErrNotAwtrix
	}
	return d, nil
}

// App looks up BCP Clock on the clock.
func (c *Client) App() (App, error) {
	var apps []struct {
		Name   string `json:"name"`
		Origin string `json:"origin"`
		Meta   struct {
			Name    string `json:"name"`
			Version string `json:"version"`
		} `json:"meta"`
	}
	if err := c.call(http.MethodGet, "/api/v1/apps", nil, &apps); err != nil {
		return App{}, err
	}
	for _, a := range apps {
		if a.Name == AppName {
			return App{Installed: true, Ours: a.Origin == "script" && a.Meta.Name == AppTitle,
				Version: a.Meta.Version}, nil
		}
	}
	return App{}, nil
}

// Install uploads the script of the given name (AppName, ConfigName), replacing an installed one; its
// settings and saved state are kept.
func (c *Client) Install(name string, source []byte) error {
	var answer struct {
		OK    bool      `json:"ok"`
		Error *apiError `json:"error"`
	}
	if err := c.call(http.MethodPut, "/api/v1/apps/script/"+name, source, &answer); err != nil {
		return err
	}
	if answer.Error != nil {
		return fmt.Errorf("the app is installed but AWTRIX NG cannot run it: %w", answer.Error)
	}
	if !answer.OK {
		return errors.New("AWTRIX NG did not install the app")
	}
	return nil
}

// Uninstall removes the script of the given name together with its settings and saved state.
func (c *Client) Uninstall(name string) error {
	return c.call(http.MethodDelete, "/api/v1/apps/"+name, nil, nil)
}

var versionLine = regexp.MustCompile(`(?m)^# @version .*$`)

// SetVersion writes the release version into the app's header.
func SetVersion(source []byte, version string) ([]byte, error) {
	if !versionLine.Match(source) || strings.ContainsAny(version, "\r\n") {
		return nil, errors.New("the AWTRIX NG app in this installer has no version line")
	}
	return versionLine.ReplaceAllLiteral(source, []byte("# @version "+version)), nil
}
