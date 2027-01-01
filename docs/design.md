# Design notes

This page explains how VisorMesh works and why it's built this way. The details of the current board are in its own [design notes](../hardware/sb-lora/rev2/design-notes.md).

## The Visor is a terminal

The Visor doesn't do any mesh networking itself. A separate radio runs MeshCore's companion firmware and handles LoRa, routing and encryption. The Visor shows your messages and sends the radio commands.

There are two reasons. MeshCore's Ed25519 and X25519 encryption would be painfully slow on the Visor's processor, a 33 MHz DragonBall VZ. And the radio has to keep listening while the Visor sleeps.

The companion protocol suits this well. It's only small frames of bytes over a serial link, which the Visor handles easily.

## Power

The Visor Neo runs on two AAA batteries. An SX1262 draws over 100 mA when it transmits at 22 dBm, so the radio never runs from them. It has its own LiPo on the module, charged through the XIAO's USB-C port.

The Visor can sleep whenever it likes. The radio holds messages until the app asks for them, so when the Visor wakes, the app fetches messages until there are none left.

## How the Visor reaches the radio

Everything above the link itself is the same whichever way the radio is connected. `palm-client/src/transport.h` is the interface, and there are two versions of it:

- **Slot:** the SB-LoRa module. Its UART sits on the Springboard bus, so the app reads and writes it like memory, with an interrupt when data arrives.
- **USB or Serial:** the Visor's cradle, through Palm OS's Serial Manager. The Visor can't be a USB host, so over USB it needs a bridge program on a Mac between it and the radio.

Two other ideas were considered and dropped. Infrared would have needed line of sight to the radio. The Intel/Xircom SpringPort Wireless Ethernet module could have reached a radio over Wi-Fi, but it's rare and dates from the WEP era.

## The companion protocol

The link runs at 115200 8N1. The radio is the server and the app is the client.

Each frame starts with one byte for its direction, followed by a 2-byte little-endian length. Frames from the radio start with `>` (`0x3E`), and frames from the app start with `<` (`0x3C`). The contents can be up to 172 bytes (`MAX_FRAME_SIZE`).

A good first test of any link is `CMD_DEVICE_QUERY`, which is `<`, the length, then `0x16 0x03`. The radio should answer with DEVICE_INFO. Besides answering commands, the radio sends its own notices, with codes of `0x80` and up, when something happens.

The 68k processor is big-endian and the protocol is little-endian, so `protocol.c` puts numbers together byte by byte.

## The module

The XIAO and the Wio-SX1262 sit on a board of our own, SB-LoRa. Beside them are a flash chip and the UART.

The flash holds a small installer, VisorMesh and the world map. When you plug the module in, the installer copies VisorMesh to the Visor if it's missing or older, and opens it. The app then runs from the Visor's own memory. It can't run from the module, because its interrupt handler would disappear when you pulled the module out, and the Visor would reset.

The slot and the XIAO have separate power supplies, and only level translators connect the two sides. Neither can feed power into the other. The board can also be set up to charge through the slot's VDOCK pin, but that jumper (JP1) is left open.

Rev 1 worked differently. It had no flash, and reached the radio through an SC16IS740 bridge chip over SPI, using a bus trick and a connector footprint from Dmitry Grinberg's springSD. Version 0.2 was the last app to support it. The [rev 1 README](../hardware/sb-lora/rev1/README.md) describes that board.

## The app

The app is written in C for Palm OS 3.5, built with GCC 2.95 and PilRC. It keeps contacts, channels and messages in Palm databases, so they survive a restart.

Palm OS limits each piece of program code to 32 KB, so the app is split into several segments. `palm-client/src/sections.h` has the rules for what goes where.

The target is the Visor Neo with Palm OS 3.5.2H3.0 and 8 MB of memory.
