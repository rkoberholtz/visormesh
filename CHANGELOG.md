# Changelog

Releases of the VisorMesh Palm app (`v*` tags). SB-LoRa hardware revisions are tagged `hw-v*` and logged in [docs/progress.md](docs/progress.md).

The format follows [Keep a Changelog](https://keepachangelog.com). A release tag fails unless this file has an entry for its version, and that entry becomes the release notes.

## [Unreleased]

### Added

- An @ on black in the title bar, next to the battery, while a mention of you is unread in any conversation, muted channels too. On the conversation list, the one it's in shows an @ by its unread count.

## [0.11.1] - 2027-01-02

### Added

- On the conversation list, a row flashes when a message arrives in it. Muted channels don't.

### Fixed

- Reconnecting froze the app for many seconds when many contacts had changed since the last time, as after a night on a busy mesh: about 16 seconds with 340 of them, now about 1.
- The app was slow to answer taps on a busy mesh, as every advert the radio heard redrew the screen. Only Contact Details does that now, as it's the one that shows them.

## [0.11.0] - 2027-01-01

### Added

- A song in a conversation shows how many voices it has, its tempo and a strip of its notes, with a playhead while it plays. The voice the Visor plays is solid and the others are dotted.
- Tap a song's notes for the Song Player: each voice with its instrument and notes, the drums, and a mark by each that sounds. Tap a voice to hear that one instead of the first.

### Changed

- Radio Stats shows about how much of the radio's battery is left, as a percentage, and its bar moves with it instead of in seven steps.
- Pictures in a conversation are drawn in 16 greys. They were black and white until you tapped one, which lost most of a shaded picture. Conversations without a picture stay in black and white.
- The drawing screen shows the Grey and Light pens as greys.

### Fixed

- Question marks after an emoji: some apps hide a few invisible characters in a message, and each showed as one. They're left out now.
- More characters show as the nearest the Visor has, not a question mark: ⋆ and other stars, ™, ‼, arrows, circles and squares, the pieces of (╯°□°)╯︵ ┻━┻, and letters in fancy styles. ☆ and ➡ showed as a smiley. Messages already on the Visor stay as they are.
- In a channel with many pictures, the newest messages could be missing from the conversation.
- The battery in the title bar is read again when the Visor wakes, if it's been 5 minutes. It only counted time with the screen on, so it could stay the same for hours on the module, and the low-battery warning could come late.

## [0.10.0] - 2027-01-01

### Added

- Messages, pictures and reactions can be made while offline. Send offers to connect and send now, or to keep it, and it then goes out at the next connection. Tap a waiting one to take it back.
- Your messages on a channel show how many repeaters your radio heard passing them on; Path Details lists them.
- A repeater's or room's password can be remembered, if you tick the box when logging in. More > Forget Password removes it.
- More > Battery History on a repeater or room draws its battery voltage from the Status readings you've asked for.
- About shows which build it is when it isn't a release, such as "0.9.0 dev 39f39c4".
- Trace Path lists the repeaters you've put in by name.

### Changed

- The conversation list shows what was last said, not who said it: there's only room for about ten characters. Yours start with a star. A name has the whole row while there are no messages beside it.
- The small letters m and w are wider, so they no longer read as an H. The large full stop no longer looks like a plus.
- Heard Packets in the large text size shows the time without seconds and shorter packet types.
- Preferences keeps the last background check under "Check when closed". Done is at the left there, in Serial Ports and in Flood Scopes, as on the other screens.

### Fixed

- Text you hadn't sent was lost when you left a conversation or the app. Each conversation now keeps its own.
- A picture sent on a channel carried your name wrongly if it has an emoji or another character the Visor's own set lacks.
- Node showed a guess at the radio's clock while it wasn't connected.
- In the large text size, a contact's public key ran off the screen; it now takes three rows. Its heard list and Heard Packets had columns running into each other.
- A long name's label in a conversation ran off the screen in the large text size.
- Long lines in a repeater's console ran under the scroll bar.
- Find Route's advice when a person doesn't answer was cut short in the large text size.
- A long radio name on the Node screen was cut off without an ellipsis.
- Your own name in Contacts was cut with room to spare.

## [0.9.0] - 2026-12-31

### Added

- 30 more emoji have their own picture, 42 in all, chosen by what people use on the mesh: duck, eagle, bat, llama, beaver, shamrock, running shoe, laptop, weather, more faces and hands, and others. Similar ones share a picture. Messages already on the Visor keep their smileys.
- Options > Insert Emoji... in a conversation puts one in the message you're writing.

### Changed

- The emoji picker for reactions shows all 42.
- A flag shows as its country's letters ("US"), and a joined emoji, such as a shrugging man, as one picture instead of two.

### Fixed

- Emoji show on the writing lines, in the lists of names, in name fields and in the titles of conversations and contacts. Those used Palm's own font, which drew other characters for them.
- A mention or reaction to someone whose name the Visor can't show exactly, such as one with an emoji it has no picture for, is sent with their real name, so their app knows it's for them. Mentions of your own name are noticed in the same way.
- Control characters in a received message are left out instead of showing as boxes.

## [0.8.0] - 2026-12-31

### Added

- My Position, in Node's Options menu and the Map menu: sets the radio's own position, typed in or tapped on the map, and whether its adverts carry it. The Map shows it as a star.
- Find, on a contact's Trace / Route: asks the mesh for a route to it and lists the repeaters there and back. Set Route then uses it. People answer if they share telemetry with you, repeaters and rooms once you've logged in.

### Changed

- Sketches: pen strokes take about 12% less of a message, at the same accuracy, so more drawing fits in a picture.
- Sketches: Cancel and Picture > Clear ask before throwing a drawing away.
- Node says how far the radio's clock is out, from 3 minutes, and to check UTC when it's a whole number of hours. It only showed "MISMATCH" past 7 days.
- Contacts > Adding Contacts is now Auto-Add, a contact's type is "Person" rather than "Companion" or "Chat", and errors are titled VisorMesh, not Settings.
- Preferences has a heading over the sounds.
- Radio Stats is laid out to be read at a glance: bars for the battery and storage, a table of what was heard and sent, and a noise graph with a line over grey, in steps of 5 dB.
- SB-LoRa Test and Font Preview are only in Node's Options menu.
- Map: the scale bar has a white background, so names don't run through it.

### Fixed

- Sketches: a pen stroke that went out and straight back could lose its tip.
- Home: with more than about 55 people in the contacts, direct conversations with those further down the list weren't shown, even with unread messages, and nor were pinned ones. People without messages now make way for them.
- A repeater's console listed Clear Messages, Message Actions, Insert Mention and Send Picture in its menus, where they did nothing.
- Trace / Route: with 3-byte path hashes, a contact's own route was refused ("Hops are hex codes of..."), so it couldn't be traced or changed. A route too long for the field was also cut when set again.
- Lists that stopped partway through the contacts: Add on Trace Path and the @mention list at 40 names, and the Map at 150 nodes. They take all of them now.
- The advice for a radio clock that's ahead was wrong: restarting the radio doesn't set it back.

## [0.7.0] - 2026-12-31

### Added

- Favourite contacts: More > Favourite on a contact. They're listed first in Contacts with a heart, the picker there can show only them, and Remove Stale Contacts keeps them. It's the radio's own setting, so other MeshCore apps see it too.
- Contacts > Adding Contacts chooses which nodes the radio adds by itself: people, repeaters, rooms or sensors, from how far away, and whether a new one replaces the oldest when the list is full.
- Contacts > Not Added lists the nodes heard that weren't added, to add one yourself.
- A notice when the radio's contact list is full, and the count in Contacts' title shows the limit when it's near.

### Changed

- The new node sound plays once for a node the radio doesn't add, not at each of its adverts.
- A contact the radio replaces with a new one leaves the Visor's list too, without a refresh.

### Fixed

- A contact's page said "now ago" for one heard in the last minute.
- The note on Add Contact touched the buttons under it.

## [0.6.0] - 2026-12-31

### Added

- Find Messages (the Find button on Home, or the Go menu) lists the messages with some text in them, or in their sender's name, as you write. Tap one to open its conversation there; Back returns to the results.
- The Visor's own Find button looks in VisorMesh's messages too. Like other apps' results, it finds words that start with the text.
- Copy Text and Save to Memo in a message's actions. The memo has the text, who sent it, where and when.

## [0.5.0] - 2026-12-31

### Added

- The title bar shows the radio's battery, to the left of "online", on Home and in conversations.
- A warning when the radio's battery is low, and another when it's almost empty.
- Delete Message in a message's actions, and Clear Messages for a whole conversation: in its Edit menu, or tap and hold it on Home. Only the Visor's copy goes.

### Fixed

- The actions popup for a message in the middle of the screen could start above its top edge.

## [0.4.0] - 2026-12-31

### Added

- Contacts has a Find field, which narrows the list to names with the text in them as you write, and a picker for people, repeaters, rooms or sensors.
- A basic map of the world comes with the module, for the Map screen to use when there's no map of your own area: coasts, borders and cities, with main roads and rivers in the lower 48 states and southern Canada. Map > Local/World Map switches between them. A module already written needs VM Updater run again.
- The Map screen has a scale bar, in miles or kilometres as the Visor's Formats preferences say.

### Changed

- Busy channels and rooms no longer push out direct messages. The app still keeps 500 messages, and the newest 200 direct ones stay until newer direct ones replace them.
- The SB-LoRa Test shows the flash chip's size, and calls the slot's address space a window, so its 16 MB no longer reads as the size of the chip.

## [0.3.3] - 2026-12-31

### Changed

- The module's installer no longer shows in the launcher as "VM Module", next to VisorMesh. A module already written needs VM Updater run again.

The app is the same as 0.3.2 apart from its version number.

## [0.3.2] - 2026-12-31

### Fixed

- On the Slot link, the app asks the radio for messages when the Visor wakes. It used to wait for the radio to announce one, so a missed announcement left messages in the radio until the next one came.

## [0.3.1] - 2026-12-31

### Added

- Releases include VM Updater (`VMUpdater-<version>.prc`), which writes VisorMesh to an SB-LoRa rev 2 module's flash. Until now it had to be built.

The app is the same as 0.3 apart from its version number.

## [0.3] - 2026-12-27

### Added

- sq1 songs (meshseq), sent as `sq1:` text or as channel data: a message that is just a song shows as one line, "[song 0:12]" and the song's own message, and a tap (or Message Actions > Play Song) plays it on the Visor's speaker, the first voice as beeps. Songs that ask to loop repeat for up to three minutes, and a second tap stops one. A song inside other text stays as text, and Play Song still plays it. The home screen and replies say "[song]".
- VisorMesh can live on the SB-LoRa rev 2 module: `make rom` builds VM Updater, which writes it to the module's flash. When the module goes in, VisorMesh is installed if it's missing or older, and opens.

### Changed

- The Slot link and Options > SB-LoRa Test are for the SB-LoRa rev 2 board (a TL16C2550 UART on the slot's bus), and no longer work with rev 1. Boards marked v0.2 need U2 pins 21 and 22 bridged.
- The SB-LoRa Test also reads the module's flash IDs and checks that every data and address line reaches the flash, naming the ones that don't.

### Fixed

- Contacts with blank or garbled names over the Slot link: when the link lost bytes, a damaged contact was saved as if it were fine. Now only contacts that arrived whole are kept, and the list is loaded again to fill in the rest; if that can't be done, the old list stays. The link also loses far less: receiving is faster, its buffer is eight times larger, and the list is saved once it has all arrived.
- Messages that lose bytes over the Slot link: the part that arrived is shown, ending in "[part lost]", where it could be garbled, filed under the wrong conversation or dropped along with the connection. If nothing can be shown, an alert says so. Channels and settings that arrive damaged are asked for again.
- Home, large text: the unread count sat right against the age, so 1 unread message from 25 minutes ago read as "125m". They're now kept apart, and a long name is cut to fit.

## [0.2] - 2026-12-07

### Added

- Builds on GitHub: every push to `main` and every pull request builds and tests the app, and the `.prc` can be downloaded from the run.
- Releases on GitHub as well as Gitea, with the `.prc` and its SHA256SUMS.
- MCOimg pictures, sent as channel data (MCO Advanced) or as `im3:` text (MeshCore Open, MeshMonitor), are drawn in the conversation in 16 greys, and a tap (or Message Actions > View Image) shows one enlarged. `im4:` (v4) pictures are drawn too, to fit the screen: shapes, curves and raster layers, with their text in the app's own fonts (MCOtxt, all seven languages; characters the fonts lack show as "?"). The home screen and replies say "[image]" instead of the encoded text.
- Pictures can be sent: Options > Send Picture... in a conversation opens a sketch screen (pen, line, box and oval, four greys, three widths, filled or not, undo). The picture goes as an MCOimg v4 picture, as channel data on a channel (as MCO Advanced sends it) or as `im4:` text in a DM, after asking. A meter shows how much of one message it takes, and a figure that would go over is refused.
- Telemetry sharing, so other nodes can poll the radio: Node Settings > Sharing... sets who may ask it for base telemetry (battery and temperature), location and environment readings (nobody, contacts you allow, or everyone), and More > Share Telemetry on a contact sets which of them that contact is allowed. The contact's page shows what it's allowed.
- Options > Set Radio Clock sets the radio's clock to the Visor's, after asking. The radio only lets its clock move forward, so a radio that's ahead says so.

### Fixed

- Binary data on a channel (such as a picture from MCO Advanced) dropped the connection to the radio, and the message was lost.

## [0.1] - 2026-11-11

First release: the Palm client, talking to a MeshCore companion radio over the Visor's USB cradle and a bridge on a Mac.

### Added

- Home screen with conversations (pinned, channels, direct), conversation screen with direct and channel messages, send with ack tracking, and reactions.
- Contacts (block senders, remove stale contacts), channels (add, mute, per-channel flood scope) and node settings (name, radio preset and parameters, TX power, path hash).
- Beaming contacts and channels to another Palm over IR.
- Flood scopes: manage the list, set the default, and discover them from neighbouring repeaters.
- Repeater login and status, trace, packet and stats screens.
- Map of contacts on a basemap database.
- Notification sounds per kind of event, a background check for new messages, and a larger text option.
