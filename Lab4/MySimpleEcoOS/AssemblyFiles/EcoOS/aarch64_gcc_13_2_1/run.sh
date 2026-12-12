#!/bin/bash
display="${QEMU_DISPLAY:-cocoa}"
framebuffer=()
if [[ "$display" == cocoa || "$display" == cocoa,* ]]; then
  # A mode change from Cocoa's initial 640x480 makes QEMU recalculate its Retina viewport.
  framebuffer=(-global bcm2835-fb.xres=800 -global bcm2835-fb.yres=600)
fi

exec qemu-system-aarch64 \
  -M raspi3b \
  "${framebuffer[@]}" \
  -kernel kernel8.img \
  -serial stdio \
  -d guest_errors,unimp -D qemu.log \
  -trace 'enable=bcm2835_mbox*' \
  -display "$display"

