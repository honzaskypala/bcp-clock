The installer embeds `bcpd` and `libbcpboot.so` (stock firmware) and `bcp.ax`, `bcp-config.ax` (the scripts for AWTRIX NG) from this folder.
`tools/tc002_build_installer.sh` builds or copies them here and removes them again after the build; they are not part of
the repository.
