# VisorMesh user guide

How to use the app once it's on the Visor. To install it, see [Getting it onto the Visor](../README.md#getting-it-onto-the-visor).

**[Connecting](#connecting)** | **[Home](#home)** | **[Conversations](#conversations)** | **[Find Messages](#find-messages)** | **[Contacts](#contacts)** | **[Repeaters and rooms](#repeaters-and-rooms)** | **[Map](#map)** | **[Radio tools](#radio-tools)** | **[Preferences](#preferences)**

Two things work the same everywhere:

- **Tap and hold** a row in Home or a conversation for what you can do with it.
- **The Go menu** moves between screens: Conversations, Contacts, Node, Map, Find Messages, Heard Packets, Radio Stats and Trace Path.

## Connecting

| Node | Settings |
|---|---|
| ![Node: the link, the radio's settings and both clocks](images/screen-node.png) | ![Node Settings: name, preset, radio settings, UTC and path hash](images/screen-node-settings.png) |

Node (the button on Home) shows the radio and how the Visor reaches it. **Link** is Slot for the SB-LoRa module, or USB or Serial for a radio connected another way.

Settings on that screen has the radio's name, preset, frequency, power and path hash. They're saved on the radio, and must match the rest of your mesh.

**Set UTC there to your time zone's hours from UTC**, such as -5 for US Eastern in winter. The Visor doesn't know its time zone, and a wrong value puts the wrong time on the messages you send. Change it when the clocks change.

The last line on Node is the radio's clock, while it's connected. When it's 3 minutes or more out, the line says by how much, as in the picture. If that's a whole number of hours, check UTC first. The radio's clock can't be set back: if it's ahead and UTC is right, turn the radio off, battery included, for longer than it's ahead, then connect again.

Home and conversations show "online" at the top right while connected, with the radio's battery beside it. When it isn't connected, tap that corner to connect. A warning appears when the battery is low.

## Home

| Home | Tap and hold a channel |
|---|---|
| ![Home: pinned, channels and direct conversations](images/screen-home.png) | ![A channel's actions](images/screen-home-menu.png) |

Pinned conversations come first, then channels, then direct messages. A dot and a number are the unread messages, followed by the age and start of the newest. Tap a conversation to open it.

Tap and hold a channel to pin or mute it, set its flood scope, leave it or clear its messages. Clearing only removes the Visor's copy. Channel > Add Channel... adds one.

## Conversations

| Channel | Direct messages | Tap and hold a message |
|---|---|---|
| ![The Public channel](images/screen-public.png) | ![Direct messages, with delivery marks](images/screen-dm.png) | ![A message's actions](images/screen-message-menu.png) |

Write on the lines at the bottom and tap Send, or make the Graffiti return stroke. The count shows how much of a message you've used. Your own name has a star; the figure after a received message is its signal-to-noise ratio.

In a direct conversation, a tick means the message was delivered. Tap one that failed to send it again.

On a channel, a tick and a number after your message are the repeaters your radio has heard passing it on. Path Details (tap and hold) lists them. No number doesn't mean nobody got it: your radio only hears the repeaters near it.

| Heard by three repeaters | Its Path Details |
|---|---|
| ![A channel message with a tick and a 3 after it](images/screen-heard-by.png) | ![The repeaters that passed it on, by name](images/screen-path.png) |

**Writing while offline:** Send asks whether to connect and send now, or later. Later keeps the message, marked "..", and sends it when the app next connects. Tap it before then to take it back. Pictures and reactions work the same way: tap one that's waiting to see or stop it, though a picture you stop is deleted. One that couldn't be sent has a cross. Use Retry (tap and hold) for a message or picture, or react again. What you've written but not sent stays in its conversation when you leave it or the app.

| Send while offline | Waiting for the next connection |
|---|---|
| ![Connect, Later or Cancel](images/screen-offline.png) | ![A message marked with two dots](images/screen-waiting.png) |

- **Mention someone:** tap their message on a channel, or write `@` and pick a name.
- **Add an emoji:** Options > Insert Emoji... Ones the Visor has no picture for show as a smiley; tap an emoji in a message to see it larger, with its name.
- **React, reply, copy, save to Memo Pad, block or delete:** tap and hold the message. Deleting only removes the Visor's copy.
- **See who reacted:** tap the reactions under a message.
- **Older messages:** tap the line at the top of the list.

![The reactions to pick from](images/screen-react.png)

### Pictures

| Sketch screen | Drawn, ready to send |
|---|---|
| ![The empty sketch screen](images/screen-sketch.png) | ![A rabbit drawn with the pen, 137 of 141 bytes](images/screen-sketch-drawn.png) |

Options > Send Picture... opens a sketch screen with a pen, lines, boxes and ovals. A picture has to fit in one message, so watch the count at the top. Picture > Undo Last takes back the last thing drawn.

Pictures other people send are drawn in the conversation. Tap one to enlarge it.

### Songs

| A song | Playing |
|---|---|
| ![A song in a channel, 8 seconds long](images/screen-song.png) | ![The same song while it plays](images/screen-song-playing.png) |

A song made with [meshseq](https://github.com/gurton-thego/meshseq) shows as one line with its length. Tap it to play it on the Visor's speaker, and tap again to stop.

## Find Messages

![Messages with the text written](images/screen-find.png)

Tap Find on Home and write part of a message or a sender's name. The list narrows as you write. Tap a result to open its conversation at that message; Back returns to the results.

## Contacts

| Contacts | A favourite | Add Contact |
|---|---|---|
| ![Contacts, favourites first](images/screen-contacts.png) | ![A favourite contact's page](images/screen-favourite.png) | ![Adding a contact by its key](images/screen-add-contact.png) |

Your own node is first, then favourites, then everyone else by name, with when each was last heard. Circles are people and triangles are repeaters. Write in Find to narrow the list, or use the picker beside it to show only favourites or one type.

Tap a contact for its key and the times your radio heard it directly. **More** there has Favourite, Share Telemetry, Beam, Remove and others that suit the type.

Add is for a node your radio hasn't heard yet: it needs the node's 64-digit public key.

The Contacts menu looks after the radio's list, which has a limited size:

![Auto-Add: what the radio adds by itself](images/screen-adding.png)

- **Auto-Add...** chooses which kinds of node the radio adds by itself, from how far away, and whether a new one replaces the oldest when the list is full.
- **Not Added...** lists nodes heard since the app opened that the radio left out. Tap one to add it.
- **Remove Stale Contacts...** clears out old ones. It keeps favourites, contacts you have messages with, ones never heard and ones you're logged into.

## Repeaters and rooms

| A repeater's page | Admin console |
|---|---|
| ![A repeater's page: advert, key and what was heard directly](images/screen-repeater.png) | ![Commands and replies in a repeater's console](images/screen-admin.png) |

Tap Login on a repeater's or room's page and give its password. A room opens its posts; a repeater opens its admin console. There, Status and Telem ask for readings, and Cmds lists common commands. Those ending in "..." wait for you to finish them; the others are sent at once.

Tick **Remember it on this Visor** when you log in, and Login won't ask for that one's password again. Anyone holding the Visor can then log in to it too. More > Forget Password removes it, and so does removing the contact. HotSync doesn't copy these passwords to the computer.

**Battery history:** each Status you ask for keeps the battery's voltage. More > Battery History shows them as a graph, up to 64 readings. Nothing is asked for by itself.

| Log In | Battery History |
|---|---|
| ![The password, and the box to remember it](images/screen-login.png) | ![A solar repeater's voltage over 16 days, with a dip in dull weather](images/screen-battery.png) |

## Map

| World map | Your own area |
|---|---|
| ![The world map, with nodes around Philadelphia](images/screen-map-world.png) | ![A local map: roads and parks, with named nodes](images/screen-map.png) |

The map shows contacts that share a position. Drag to move it, and use - and + or the scroll buttons to zoom. Tap a node to select it, and tap it again to open its page.

The world map comes with the module. A detailed map of your own area is made on a computer with the [Map Picker](../README.md#map-picker). Map > Local/World Map switches between them, and the Map menu can also hide the basemap or the lines between neighbours.

**Your own position:** Map > My Position... (also in Node's Options menu) sets where your radio is. Type the latitude and longitude, or use Tap on Map: zoom in first, then tap the place. The map shows it as a star. Tick **Send it in my adverts** only if you want others to see it: anyone on the mesh can, from the next advert you send. To remove your position, empty both fields.

![My Position: latitude, longitude and whether adverts carry it](images/screen-position.png)

## Radio tools

| Radio Stats | Heard Packets |
|---|---|
| ![The radio's battery, traffic and noise floor](images/screen-stats.png) | ![The last packets the radio received](images/screen-packets.png) |

- **Radio Stats:** battery, uptime, traffic, and a graph of the noise floor over the last five minutes.
- **Heard Packets:** what the radio received while the app was open, newest first. Tap one to see it in full.
- **Trace Path:** sends a trace through repeaters you choose and shows how well each heard it. The repeaters you've put in are listed by name.

![Trace Path: the repeaters put in, by name](images/screen-trace.png)

**Finding a route to a contact:** open the contact, then More > Trace / Route, and tap Find. The radio floods a request, and the answer lists the repeaters it went through, there and back. Set Route makes it the contact's route, so messages go that way instead of flooding. A person only answers if they share telemetry with you, and a repeater or room only once you've logged in to it.

## Preferences

![Preferences](images/screen-preferences.png)

Options > Preferences... sets the text size and which events make a sound. **Check when closed** has the Visor look for new messages every so often while VisorMesh is closed.
