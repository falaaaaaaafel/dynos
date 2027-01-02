---
name: systemd-unit
description: Writes a systemd service, and a timer if it has to run at certain times.
words: write/make/create/generate/give systemd unit/service/timer, write/make/create/generate/give systemd user unit/service/timer, systemd unit/service/timer for/that/to/untuk, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan unit/service/timer/layanan systemd, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan systemd unit/service/timer
gives: code
most: 500
---
Write a systemd unit for what is asked. A user unit (~/.config/systemd/user), unless it needs root.

Rules:
- Full paths in ExecStart; %h is the home folder. No pipes there: if they are needed, use /bin/sh -c '...'.
- A program that keeps running: Type=exec and Restart=on-failure. One that ends: Type=oneshot, without Restart.
- User unit: WantedBy=default.target. System unit: WantedBy=multi-user.target.
- At certain times: also a .timer with OnCalendar=, Persistent=true and WantedBy=timers.target. Then the service has no [Install].
- The name of each file stands in a comment above it. The last comment is the command that turns it on.

Example of a timer:
```ini
# backup.timer
[Unit]
Description=Backup every evening
[Timer]
OnCalendar=*-*-* 20:00
Persistent=true
[Install]
WantedBy=timers.target
# systemctl --user enable --now backup.timer
```
