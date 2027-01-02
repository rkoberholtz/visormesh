# VisorMesh user guide

This guide covers using the app once it's on your Visor. If it isn't yet, start with [Getting it onto the Visor](../README.md#getting-it-onto-the-visor).

**[Connecting](#connecting)** | **[Home](#home)** | **[Conversations](#conversations)** | **[Find Messages](#find-messages)** | **[Contacts](#contacts)** | **[Repeaters and rooms](#repeaters-and-rooms)** | **[Map](#map)** | **[Radio tools](#radio-tools)** | **[Preferences](#preferences)**

Two things are worth knowing before you start. You can tap and hold a row on Home or in a conversation to see what you can do with it. And the Go menu, in the menu bar at the top, takes you to any of the main screens.

## Connecting

| Node | Settings |
|---|---|
| ![Node: the link, the radio's settings and both clocks](images/screen-node.png) | ![Node Settings: name, preset, radio settings, UTC and path hash](images/screen-node-settings.png) |

Tap **Node** on Home. Under Link, choose Slot if your radio is in the SB-LoRa module. USB and Serial are for a radio connected some other way. Then tap **Connect**.

You'll see "online" at the top right of Home and your conversations while you're connected, next to the radio's battery level. If it says "offline", tap it to connect. The app warns you when the radio's battery is low.

An **@** on black next to the battery means someone has mentioned you and you haven't read it yet. On Home, the conversation it's in has an @ by its unread count. Open that conversation and the mark goes away.

### Set up the radio

Tap **Settings** on the Node screen to change the radio's name, frequency, power and path hash. These are saved on the radio. The frequency, bandwidth and the other radio settings have to match the rest of your mesh, or you won't hear anyone.

### Set your time zone

The Visor doesn't know which time zone it's in, so you have to tell it. In Settings, set UTC to the number of hours you are from UTC, such as -5 for US Eastern time in winter. If it's wrong, your messages go out with the wrong time. Remember to change it when the clocks change.

### If the radio's clock is wrong

While you're connected, the bottom line of the Node screen shows the radio's clock. If it's 3 minutes or more out, the line says by how much.

If it's out by a whole number of hours, check your UTC setting first. If that's right and the radio is ahead, you'll need to turn it off for longer than it's ahead, with its battery disconnected too. This is the only way, because the radio won't let its clock be set back. Then connect again.

## Home

| Home | Tap and hold a channel |
|---|---|
| ![Home: pinned, channels and direct conversations](images/screen-home.png) | ![A channel's actions](images/screen-home-menu.png) |

Home lists your conversations: the ones you've pinned, then channels, then direct messages. Each row shows how long ago the last message arrived and how it starts. If there's a dot with a number, that's how many messages you haven't read. Tap a row to open the conversation.

Tap and hold a channel to pin it, mute it, leave it or clear its messages. Clearing only removes the copies on your Visor. You can also set the channel's flood scope here, which limits the region its messages are passed on in.

To join another channel, use Channel > Add Channel...

## Conversations

| Channel | Direct messages | Tap and hold a message |
|---|---|---|
| ![The Public channel](images/screen-public.png) | ![Direct messages, with delivery marks](images/screen-dm.png) | ![A message's actions](images/screen-message-menu.png) |

### Send a message

Write on the lines at the bottom and tap **Send**. You can also make the Graffiti return stroke. The count next to the buttons shows how much of the message you've used.

Your own messages have a star by your name. The number after someone else's message, such as +5, is its signal-to-noise ratio in dB.

If you leave before sending, what you wrote will still be there when you come back, even if you close the app.

### Check whether it got through

In a direct conversation, a tick means the message was delivered and a cross means it wasn't. Tap a message with a cross to send it again.

Channels don't confirm delivery, but your radio can hear nearby repeaters passing your message on. The number after the tick is how many it has heard. Tap and hold the message and choose Path Details to see which ones.

| Heard by three repeaters | Its Path Details |
|---|---|
| ![A channel message with a tick and a 3 after it](images/screen-heard-by.png) | ![The repeaters that passed it on, by name](images/screen-path.png) |

If there's no number, the message may still have got through. Your radio only hears the repeaters close to it.

### Write while you're offline

If you tap Send while you're offline, the app asks what you want to do. **Connect** connects to the radio and sends the message now. **Later** keeps it and sends it the next time you connect.

| Send while offline | Waiting for the next connection |
|---|---|
| ![Connect, Later or Cancel](images/screen-offline.png) | ![A message marked with two dots](images/screen-waiting.png) |

A waiting message has dots after it. If you change your mind, tap it and choose **Don't Send**, and the text goes back to the writing lines if they're empty.

Pictures and reactions can wait in the same way. Be careful with Don't Send on a picture, because it deletes the drawing.

If something couldn't be sent, it gets a cross. Tap and hold a message or picture and choose Retry. For a reaction, just react again.

### Reply, react and more

Tap and hold a message to react to it, reply, copy it, save it to Memo Pad, block the sender or delete it. Deleting only removes the copy on your Visor.

![The reactions to pick from](images/screen-react.png)

Reactions appear under the message. Tap them to see who sent them.

To mention someone on a channel, tap one of their messages, or write `@` and pick a name.

To add an emoji, use Options > Insert Emoji... The Visor has pictures for the most common ones and shows a smiley for the rest. Tap an emoji in a message to see it larger, with its name.

To see older messages, tap the line at the top of the list.

### Pictures

| Sketch screen | Drawn, ready to send |
|---|---|
| ![The empty sketch screen](images/screen-sketch.png) | ![A rabbit drawn with the pen, 137 of 141 bytes](images/screen-sketch-drawn.png) |

Choose Options > Send Picture... to draw a picture with the stylus. You have a pen, lines, boxes and ovals. The whole picture has to fit in one message, so keep an eye on the count at the top. If you make a mistake, Picture > Undo Last removes the last thing you drew.

Pictures from other people appear in the conversation. Tap one to see it larger.

### Songs

| A song | Playing | Song Player |
|---|---|---|
| ![A song in a channel, 22 seconds long with 2 voices, and a strip of its notes](images/screen-song.png) | ![The same song while it plays, with a line at the notes you hear](images/screen-song-playing.png) | ![The song's two voices and its drums, each on a row](images/screen-song-player.png) |

Songs made with [meshseq](https://github.com/gurton-thego/meshseq) show up with their length, tempo and notes. Tap the line with the length to play the song on the Visor's speaker, and tap it again to stop. While it plays, a line moves along the notes.

Tap the notes to open the Song Player, which has a row for each voice and one for the drums. A small square marks the ones that are sounding. The Visor can only play one voice at a time, and it starts with the first. Tap another voice to hear that one instead. It doesn't play the drums.

## Find Messages

![Messages with the text written](images/screen-find.png)

Tap **Find** on Home and write part of a message or a sender's name. The list gets shorter as you write. Tap a result to open the conversation at that message, and tap Back to return to the results.

## Contacts

| Contacts | A favourite | Add Contact |
|---|---|---|
| ![Contacts, favourites first](images/screen-contacts.png) | ![A favourite contact's page](images/screen-favourite.png) | ![Adding a contact by its key](images/screen-add-contact.png) |

Your own node is at the top, then your favourites, then everyone else by name. Circles are people and triangles are repeaters. Each row also shows when that contact was last heard.

To find someone, write part of their name in Find. The picker next to it shows only your favourites, or only one type of contact.

Tap a contact to see its key and when your radio last heard it directly. Tap **More** there to make it a favourite, share telemetry with it, beam it to another Palm or remove it. The choices depend on the type of contact.

Your radio adds most contacts by itself when it hears them. To add one it hasn't heard yet, tap **Add** and enter the node's 64-digit public key.

### Keep the list tidy

The radio only has room for so many contacts. The Contacts menu has three ways to manage that:

- **Auto-Add...** lets you choose which kinds of node the radio adds by itself, and from how far away. You can also have new contacts replace the oldest ones when the list is full.
- **Not Added...** lists nodes that were heard since you opened the app but weren't added. Tap one to add it.
- **Remove Stale Contacts...** clears out old contacts. It keeps your favourites, anyone you have messages with, contacts that have never been heard and any you're logged in to.

![Auto-Add: what the radio adds by itself](images/screen-adding.png)

## Repeaters and rooms

| A repeater's page | Admin console |
|---|---|
| ![A repeater's page: advert, key and what was heard directly](images/screen-repeater.png) | ![Commands and replies in a repeater's console](images/screen-admin.png) |

Open the repeater or room from Contacts, tap **Login** and enter its password. A room opens its posts, and a repeater opens its admin console.

In the console, **Status** and **Telem** ask the repeater for its readings. **Cmds** has a list of common commands. If a command ends in "...", you finish writing it and then send it yourself. The others are sent as soon as you tap them.

### Remember a password

Tick **Remember it on this Visor** when you log in, and you won't be asked again for that repeater or room. Anyone who picks up your Visor can then log in to it too, so think about which ones you do this for.

To remove a saved password, open the contact and choose More > Forget Password. Removing the contact removes its password as well. HotSync doesn't copy saved passwords to your computer.

### Battery history

| Log In | Battery History |
|---|---|
| ![The password, and the box to remember it](images/screen-login.png) | ![A solar repeater's voltage over 16 days, with a dip in dull weather](images/screen-battery.png) |

Each time you ask a repeater or room for its Status, the app saves the battery voltage. More > Battery History shows up to 64 of these readings as a graph, which is handy for keeping an eye on a solar repeater. The app never asks for a reading by itself.

## Map

| World map | Your own area |
|---|---|
| ![The world map, with nodes around Philadelphia](images/screen-map-world.png) | ![A local map: roads and parks, with named nodes](images/screen-map.png) |

The map shows every contact that shares its position. Drag to move around, and zoom with the - and + buttons or the Visor's scroll buttons. Tap a node to select it, then tap it again to open its page.

The world map comes with the module. To get streets, make a map of your own area on a computer with the [Map Picker](../README.md#map-picker). Map > Local/World Map switches between the two. You can also use the Map menu to hide the background map, or the lines drawn between neighbours.

### Put yourself on the map

Choose Map > My Position... and enter your latitude and longitude. You can also tap **Tap on Map**, but zoom in before you tap the spot. The map shows your position as a star. My Position is in Node's Options menu too.

![My Position: latitude, longitude and whether adverts carry it](images/screen-position.png)

Only tick **Send it in my adverts** if you're happy for anyone on the mesh to see where you are. They'll be able to from the next advert you send. To remove your position, clear both fields.

## Radio tools

| Radio Stats | Heard Packets |
|---|---|
| ![The radio's battery, traffic and noise floor](images/screen-stats.png) | ![The last packets the radio received](images/screen-packets.png) |

These screens are in the Go menu.

Radio Stats shows the radio's battery, uptime and traffic, with a graph of the noise floor over the last five minutes. The battery percentage is an estimate worked out from the voltage.

Heard Packets lists what the radio has received while the app was open, newest first. Tap a packet to see all of it.

### Trace a path

Trace Path sends a packet through the repeaters you choose and shows how well each one heard it. Tap **Add** to pick the repeaters. They're listed by name, so you can check you have the right ones before tapping Trace.

![Trace Path: the repeaters put in, by name](images/screen-trace.png)

### Find a route to a contact

Messages to a contact without a known route are flooded, which means every repeater in range passes them on. If you find a route and set it, only the repeaters along the way do.

1. Open the contact and choose More > Trace / Route.
2. Tap **Find**. Your radio floods a request, and the answer lists the repeaters it went through in each direction.
3. Tap **Set Route** to use that route from now on.

You'll only get an answer from a person if they share telemetry with you. A repeater or room only answers after you've logged in to it.

## Preferences

![Preferences](images/screen-preferences.png)

Options > Preferences... is where you choose the text size and which events make a sound.

Turn on **Check when closed** if you want the Visor to look for new messages every so often while VisorMesh is closed.
