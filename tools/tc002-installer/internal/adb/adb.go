// Minimal adb client over TCP for the TC002: shell commands and file transfer (sync), no authentication
// (c) 2025 Honza Skýpala
// WTFPL license applies

// Package adb speaks the adb transport protocol directly to a device's adbd over TCP, without the adb
// server. The TC002 accepts a connection without authentication. One stream is open at a time.
package adb

import (
	"bufio"
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"net"
	"strings"
	"time"
)

const (
	cmdCNXN = 0x4e584e43
	cmdAUTH = 0x48545541
	cmdOPEN = 0x4e45504f
	cmdOKAY = 0x59414b4f
	cmdCLSE = 0x45534c43
	cmdWRTE = 0x45545257

	version    = 0x01000000 // the oldest protocol version: checksummed payloads, understood by every adbd
	maxPayload = 4096       // what that version guarantees

	syncChunk = 64 * 1024
)

var le = binary.LittleEndian

type message struct {
	cmd, arg0, arg1 uint32
	data            []byte
}

// Conn is a connection to one device.
type Conn struct {
	conn      net.Conn
	r         *bufio.Reader
	maxData   int
	nextID    uint32
	Banner    string // the device's identity, e.g. "device::ro.product.name=…;ro.product.model=…;"
	IOTimeout time.Duration
}

// Dial connects to adbd at addr (host:port) and completes the handshake.
func Dial(addr string, timeout time.Duration) (*Conn, error) {
	nc, err := net.DialTimeout("tcp", addr, timeout)
	if err != nil {
		return nil, err
	}
	c, err := NewConn(nc, timeout)
	if err != nil {
		nc.Close()
		return nil, err
	}
	return c, nil
}

// NewConn runs the handshake on an open connection.
func NewConn(nc net.Conn, timeout time.Duration) (*Conn, error) {
	c := &Conn{conn: nc, r: bufio.NewReader(nc), maxData: maxPayload, nextID: 1, IOTimeout: timeout}
	if err := c.send(message{cmdCNXN, version, maxPayload * 64, []byte("host::\x00")}); err != nil {
		return nil, err
	}
	m, err := c.recv()
	if err != nil {
		return nil, fmt.Errorf("handshake: %w", err)
	}
	switch m.cmd {
	case cmdCNXN:
	case cmdAUTH:
		return nil, errors.New("the device asks for adb authentication")
	default:
		return nil, fmt.Errorf("handshake: unexpected message %08x", m.cmd)
	}
	c.maxData = min(int(m.arg1), maxPayload*64)
	if c.maxData <= 0 {
		c.maxData = maxPayload
	}
	c.Banner = strings.TrimRight(string(m.data), "\x00")
	return c, nil
}

// Close closes the connection.
func (c *Conn) Close() error { return c.conn.Close() }

func (c *Conn) deadline() {
	if c.IOTimeout > 0 {
		c.conn.SetDeadline(time.Now().Add(c.IOTimeout))
	}
}

func (c *Conn) send(m message) error {
	hdr := make([]byte, 24)
	le.PutUint32(hdr[0:], m.cmd)
	le.PutUint32(hdr[4:], m.arg0)
	le.PutUint32(hdr[8:], m.arg1)
	le.PutUint32(hdr[12:], uint32(len(m.data)))
	sum := uint32(0)
	for _, b := range m.data {
		sum += uint32(b)
	}
	le.PutUint32(hdr[16:], sum)
	le.PutUint32(hdr[20:], m.cmd^0xFFFFFFFF)
	c.deadline()
	if _, err := c.conn.Write(append(hdr, m.data...)); err != nil {
		return err
	}
	return nil
}

func (c *Conn) recv() (message, error) {
	c.deadline()
	hdr := make([]byte, 24)
	if _, err := io.ReadFull(c.r, hdr); err != nil {
		return message{}, err
	}
	m := message{cmd: le.Uint32(hdr[0:]), arg0: le.Uint32(hdr[4:]), arg1: le.Uint32(hdr[8:])}
	if le.Uint32(hdr[20:]) != m.cmd^0xFFFFFFFF {
		return message{}, errors.New("adb: bad message magic")
	}
	n := le.Uint32(hdr[12:])
	if n > 1<<20 {
		return message{}, fmt.Errorf("adb: message of %d bytes", n)
	}
	m.data = make([]byte, n)
	if _, err := io.ReadFull(c.r, m.data); err != nil {
		return message{}, err
	}
	return m, nil
}

// ---- Streams ----

type stream struct {
	c        *Conn
	local    uint32
	remote   uint32
	buf      bytes.Buffer // received, not yet read
	closed   bool
	needOkay bool // a WRTE of ours waits for its OKAY
}

func (c *Conn) open(service string) (*stream, error) {
	s := &stream{c: c, local: c.nextID}
	c.nextID++
	if err := c.send(message{cmdOPEN, s.local, 0, append([]byte(service), 0)}); err != nil {
		return nil, err
	}
	for {
		m, err := c.recv()
		if err != nil {
			return nil, err
		}
		switch {
		case m.cmd == cmdOKAY && m.arg1 == s.local:
			s.remote = m.arg0
			return s, nil
		case m.cmd == cmdCLSE && m.arg1 == s.local:
			return nil, fmt.Errorf("adb: service %q refused", service)
		}
		// Leftovers of earlier streams are ignored.
	}
}

// pump handles one incoming message of the stream.
func (s *stream) pump() error {
	m, err := s.c.recv()
	if err != nil {
		return err
	}
	if m.arg1 != s.local {
		return nil
	}
	switch m.cmd {
	case cmdWRTE:
		s.buf.Write(m.data)
		return s.c.send(message{cmdOKAY, s.local, s.remote, nil})
	case cmdOKAY:
		s.needOkay = false
	case cmdCLSE:
		s.closed = true
		s.needOkay = false
	}
	return nil
}

func (s *stream) Read(p []byte) (int, error) {
	for s.buf.Len() == 0 {
		if s.closed {
			return 0, io.EOF
		}
		if err := s.pump(); err != nil {
			return 0, err
		}
	}
	return s.buf.Read(p)
}

func (s *stream) Write(p []byte) (int, error) {
	written := 0
	for len(p) > 0 {
		for s.needOkay {
			if err := s.pump(); err != nil {
				return written, err
			}
		}
		if s.closed {
			return written, errors.New("adb: stream closed by the device")
		}
		n := min(len(p), s.c.maxData)
		if err := s.c.send(message{cmdWRTE, s.local, s.remote, p[:n]}); err != nil {
			return written, err
		}
		s.needOkay = true
		written += n
		p = p[n:]
	}
	return written, nil
}

func (s *stream) Close() error {
	if s.closed {
		return nil
	}
	s.closed = true
	return s.c.send(message{cmdCLSE, s.local, s.remote, nil})
}

// ---- Shell ----

// Shell runs a command with /bin/sh on the device and returns its output (stdout and stderr together)
// and its exit status.
func (c *Conn) Shell(cmd string) (string, int, error) {
	const marker = "__BCP_EXIT="
	s, err := c.open("shell:" + cmd + "; echo " + marker + "$?")
	if err != nil {
		return "", 0, err
	}
	defer s.Close()
	out, err := io.ReadAll(s)
	if err != nil {
		return "", 0, err
	}
	text := strings.ReplaceAll(string(out), "\r\n", "\n")
	i := strings.LastIndex(text, marker)
	if i < 0 {
		return text, 0, fmt.Errorf("adb shell: no exit status in output %q", text)
	}
	var status int
	if _, err := fmt.Sscanf(text[i+len(marker):], "%d", &status); err != nil {
		return text, 0, fmt.Errorf("adb shell: bad exit status: %w", err)
	}
	return text[:i], status, nil
}

// ---- Sync (file transfer) ----

func syncRequest(id string, n int) []byte {
	b := []byte(id)
	return le.AppendUint32(b, uint32(n))
}

func readSyncHeader(r io.Reader) (string, uint32, error) {
	h := make([]byte, 8)
	if _, err := io.ReadFull(r, h); err != nil {
		return "", 0, err
	}
	return string(h[:4]), le.Uint32(h[4:]), nil
}

func syncFail(r io.Reader, n uint32) error {
	msg := make([]byte, min(n, 4096))
	io.ReadFull(r, msg)
	return fmt.Errorf("adb sync: %s", msg)
}

// Stat returns the mode (0 = missing), size and modification time of a file on the device.
func (c *Conn) Stat(path string) (mode, size uint32, mtime time.Time, err error) {
	s, err := c.open("sync:")
	if err != nil {
		return 0, 0, time.Time{}, err
	}
	defer s.Close()
	if _, err := s.Write(append(syncRequest("STAT", len(path)), path...)); err != nil {
		return 0, 0, time.Time{}, err
	}
	reply := make([]byte, 16)
	if _, err := io.ReadFull(s, reply); err != nil {
		return 0, 0, time.Time{}, err
	}
	if string(reply[:4]) != "STAT" {
		return 0, 0, time.Time{}, fmt.Errorf("adb sync: unexpected %q", reply[:4])
	}
	return le.Uint32(reply[4:]), le.Uint32(reply[8:]), time.Unix(int64(le.Uint32(reply[12:])), 0), s.quit()
}

// Pull copies a file of the device to w and returns the number of bytes. A missing file is reported
// without asking adbd for it: a failed transfer breaks the TC002's adbd connection.
func (c *Conn) Pull(path string, w io.Writer) (int64, error) {
	mode, _, _, err := c.Stat(path)
	if err != nil {
		return 0, err
	}
	if mode == 0 {
		return 0, fmt.Errorf("%s: no such file on the device", path)
	}
	s, err := c.open("sync:")
	if err != nil {
		return 0, err
	}
	defer s.Close()
	if _, err := s.Write(append(syncRequest("RECV", len(path)), path...)); err != nil {
		return 0, err
	}
	var total int64
	for {
		id, n, err := readSyncHeader(s)
		if err != nil {
			return total, err
		}
		switch id {
		case "DATA":
			if n > syncChunk {
				return total, fmt.Errorf("adb sync: chunk of %d bytes", n)
			}
			m, err := io.CopyN(w, s, int64(n))
			total += m
			if err != nil {
				return total, err
			}
		case "DONE":
			return total, s.quit()
		case "FAIL":
			return total, syncFail(s, n)
		default:
			return total, fmt.Errorf("adb sync: unexpected %q", id)
		}
	}
}

// Push writes r to a file on the device with the given mode (permission bits).
func (c *Conn) Push(r io.Reader, path string, mode uint32, mtime time.Time) error {
	s, err := c.open("sync:")
	if err != nil {
		return err
	}
	defer s.Close()
	spec := fmt.Sprintf("%s,%d", path, 0o100000|mode&0o7777)
	if _, err := s.Write(append(syncRequest("SEND", len(spec)), spec...)); err != nil {
		return err
	}
	buf := make([]byte, syncChunk)
	for {
		n, err := io.ReadFull(r, buf)
		if n > 0 {
			if _, werr := s.Write(append(syncRequest("DATA", n), buf[:n]...)); werr != nil {
				return werr
			}
		}
		if err == io.EOF || err == io.ErrUnexpectedEOF {
			break
		}
		if err != nil {
			return err
		}
	}
	if _, err := s.Write(syncRequest("DONE", int(mtime.Unix()))); err != nil {
		return err
	}
	id, n, err := readSyncHeader(s)
	if err != nil {
		return err
	}
	switch id {
	case "OKAY":
		return s.quit()
	case "FAIL":
		return syncFail(s, n)
	default:
		return fmt.Errorf("adb sync: unexpected %q after DONE", id)
	}
}

func (s *stream) quit() error {
	_, err := s.Write(syncRequest("QUIT", 0))
	return err
}
