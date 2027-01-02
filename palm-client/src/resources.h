#ifndef VM_RESOURCES_H
#define VM_RESOURCES_H

#define MainForm          1000
#define MainNameLabel     1001
#define MainConnectButton 1002
#define MainSerialPush    1004
#define MainUsbPush       1005
#define MainSlotPush      1013
#define MainFreqLabel     1006
#define MainModeLabel     1007
#define MainPowerLabel    1008
#define MainFirmwareLabel 1009
#define MainSettingsButton 1010
#define MainAdvertButton   1011
#define MainDoneButton     1012
#define MainMenuBar        1000
#define MainMenuPorts      1001
#define MainMenuFontPreview 1002
#define MainMenuHome       1003
#define MainMenuContacts   1004
#define MainMenuNode       1005
#define MainMenuAddChannel 1006
#define MainMenuLeaveChannel 1007
#define MainMenuSounds     1008
#define MainMenuMuteChannel 1009
#define MainMenuChannelScope 1010
#define MainMenuScopes     1011
#define MainMenuMap        1012
#define HomeMenuBar        1013   /* Go, Channel (Add), Options */
#define MainMenuShot       1015
#define MainMenuShotLater  1016
#define MainMenuAbout      1019
#define MainMenuConnect    1021   /* also a tap on "offline" in the title */
#define MainMenuMessage    1022   /* conversations: the newest message's actions (convo_form.c) */
#define MainMenuStats      1023   /* Go: Radio Stats */
#define MainMenuPackets    1024   /* Go: Heard Packets */
#define MainMenuTrace      1025   /* Go: Trace Path */
#define MainMenuMention    1026   /* conversations: insert a @mention */
#define MainMenuBeamChannel 1027  /* Channel: beam it */
#define ContactsMenuBar    1028   /* Go, Contacts (Beam, Blocked, Stale), Options */
#define MainMenuStale      1029
#define MainMenuBlocked    1030
#define MainMenuBeamSelf   1031
#define MapMenuBar         1032   /* Go, Map (Basemap, Neighbour Lines), Options */
#define MainMenuBasemap    1033
#define MainMenuNeighLines 1034
#define MainMenuOtherMap   1059
#define MainMenuSbTest     1035   /* Options: SB-LoRa Test (sb_test.c) */
#define MainMenuSetClock   1036   /* Node's Options: set the radio's clock to the Visor's */
#define MainStatsButton    1040
#define MainMenuEmoji      1064   /* conversations' Options: Insert Emoji... (ui/emoji.c) */
#define MainMenuPicture    1041   /* conversations' Options: Send Picture... (sketch_form.c) */
#define MainMenuClear      1060   /* conversations' Edit: Clear Messages... (msg_delete.c) */
#define MainMenuFind       1061   /* Go: Find Messages (search_form.c) */
#define MainMenuAdding     1062   /* Contacts: Auto-Add... (auto_add.c) */
#define MainMenuNotAdded   1063   /* Contacts: Not Added... */
#define SketchMenuBar      1042   /* Picture (Undo, Clear, Send), Options */
#define SketchMenuUndo     1043
#define SketchMenuClear    1044
#define SketchMenuSend     1045
#define AboutAlert         1020
#define ConvoChanMenuBar   1014   /* Go, Edit, Channel (Add, Leave, Mute, Scope), Options */
#define ConvoMenuBar       1017   /* Go, Edit, Options: a DM */
#define NodeMenuBar        1046   /* MainMenuBar with the developer screens */
#define MainMenuPosition   1048   /* Node and Map: My Position... (position.c) */
#define RemoteMenuBar      1047   /* Go, Edit, Options: the console */
#define EditMenuBar        1018   /* Edit only: forms with text fields */
#define MainLinkGroup     1

#define SettingsForm          1200
#define SettingsNameField     1201
#define SettingsPresetTrigger 1202
#define SettingsPresetList    1203
#define SettingsFreqField     1204
#define SettingsBwField       1205
#define SettingsSfField       1206
#define SettingsCrField       1207
#define SettingsPowerField    1208
#define SettingsHash1Push     1209
#define SettingsHash2Push     1210
#define SettingsHash3Push     1211
#define SettingsStatusLabel   1212
#define SettingsSaveButton    1213
#define SettingsCancelButton  1214
#define SettingsHashGroup     2
#define SettingsUtcField      1215
#define SettingsShareButton   1216

#define SettingsErrorAlert    2001
#define ContactInfoAlert      2002
#define RebootRadioAlert      2003

#define ContactsForm          1300
#define ContactsGadget        1301
#define ContactsScroll        1302
#define ContactsRefreshButton 1303
#define ContactsDoneButton    1304
#define ContactsAddButton     1305
#define ContactsBlockedList   1306   /* Contacts > Blocked Senders and Not Added popups */
#define ContactsFindField     1307
#define ContactsTypeTrigger   1308
#define ContactsTypeList      1309

#define ContactForm           1800
#define ContactGadget         1801
#define ContactScroll         1802
#define ContactDoneButton     1803
#define ContactMessageButton  1804
#define ContactLoginButton    1805
#define ContactMoreButton     1806
#define ContactMoreList       1807

#define ContactAddForm        1900
#define ContactAddNameField   1901
#define ContactAddChatPush    1902
#define ContactAddRoomPush    1903
#define ContactAddRepeaterPush 1904
#define ContactAddKeyField    1905
#define ContactAddAddButton   1906
#define ContactAddCancelButton 1907
#define ContactAddTypeGroup   4

#define RemoteForm            2100
#define RemoteGadget          2101
#define RemoteScroll          2102
#define RemoteField           2103
#define RemoteSendButton      2104
#define RemoteStatusButton    2105
#define RemoteTelemButton     2106
#define RemoteCmdsButton      2107
#define RemoteDoneButton      2108
#define RemoteCmdList         2109

#define RemoveContactAlert    2008

#define HomeForm              1500
#define HomeGadget            1501
#define HomeScroll            1502
#define HomeContactsButton    1503
#define HomeNodeButton        1504
#define HomeActionList        1505   /* tap-and-hold popup (home_form.c) */
#define PinAlert              1506
#define HomeFindButton        1507

#define SearchForm            3300
#define SearchGadget          3301
#define SearchScroll          3302
#define SearchField           3303
#define SearchDoneButton      3304

#define ConvoForm             1600
#define ConvoGadget           1601
#define ConvoScroll           1602
#define ConvoField            1603
#define ConvoSendButton       1604
#define ConvoBackButton       1605
#define ConvoActionList       1606   /* tap-and-hold popup (msg_menu.c) */
#define ConvoMentionList      1609   /* "@" or Options > Insert Mention (mention.c) */
#define PathAlert             1607
#define ReactionsAlert        1608

#define AdvertAlert           2004
#define RetryAlert            2005
#define LeaveChannelAlert     2006

#define ChannelForm           1700
#define ChannelNameField      1701
#define ChannelHashtagPush    1702
#define ChannelPrivatePush    1703
#define ChannelKeyLabel       1704
#define ChannelKeyField       1705
#define ChannelAddButton      1706
#define ChannelCancelButton   1707
#define ChannelNewKeyButton   1708
#define ChannelTypeGroup      3

#define PortsForm         1100
#define PortsDoneButton   1101

#define RomIncompatibleAlert 2000

#define SoundsForm            2200
#define SoundsFirstCheck      2201   /* + VM_SND_* (sounds.h), in that order */
#define SoundsDoneButton      2210
#define MuteAlert             2211
#define SoundsSmallPush       2212
#define SoundsLargePush       2213
#define SoundsTextGroup       5
#define SoundsCheckTrigger    2214
#define SoundsCheckList       2215   /* items: kCheckMinutes (sounds.c) */
#define BgNewAlert            2216
#define SoundsStatusLabel     2217   /* last background check, or the volume hint */

#define ScopesForm            2300
#define ScopesDefaultLabel    2301
#define ScopesList            2302
#define ScopesField           2303
#define ScopesAddButton       2304
#define ScopesDeleteButton    2305
#define ScopesSetDefaultButton 2306
#define ScopesClearDefaultButton 2307
#define ScopesDoneButton      2308
#define ScopeAlert            2309
#define ScopesDiscoverButton  2310

#define ChanScopeForm         2400
#define ChanScopeList         2401
#define ChanScopeOKButton     2402
#define ChanScopeCancelButton 2403

#define MapForm               2500
#define MapGadget             2501
#define MapDoneButton         2502
#define MapOutButton          2503
#define MapInButton           2504
#define MapAlert              2505

#define StatsForm             2600
#define StatsDoneButton       2601

#define PacketsForm           2700
#define PacketsGadget         2701
#define PacketsScroll         2702
#define PacketsDoneButton     2703
#define PacketsAllPush        2704
#define PacketsMsgPush        2705
#define PacketsAdvertPush     2706
#define PacketsFilterGroup    6
#define PacketAlert           2707

#define SbTestForm            3000
#define SbTestDoneButton      3001
#define SbTestRunButton       3002

#define SketchForm            3100
#define SketchGadget          3101
#define SketchPenButton       3102   /* the four tools in order: Pen, Line, Box, Oval */
#define SketchLineButton      3103
#define SketchBoxButton       3104
#define SketchOvalButton      3105
#define SketchFillCheck       3106
#define SketchSendButton      3107
#define SketchCancelButton    3108
#define SketchColourTrigger   3109
#define SketchColourList      3110
#define SketchWidthTrigger    3111
#define SketchWidthList       3112
#define SketchSendAlert       3113
#define SketchDiscardAlert    3114   /* Cancel or Clear with something drawn */

/* Telemetry sharing (share_form.c): each kind's control is followed by its list or note */
#define ShareForm             3200
#define ShareBaseTrigger      3201
#define ShareBaseList         3202
#define ShareLocTrigger       3203
#define ShareLocList          3204
#define ShareEnvTrigger       3205
#define ShareEnvList          3206
#define ShareOKButton         3207
#define ShareCancelButton     3208
#define ContactShareForm      3210
#define ContactShareBaseCheck 3211
#define ContactShareBaseNote  3212
#define ContactShareLocCheck  3213
#define ContactShareLocNote   3214
#define ContactShareEnvCheck  3215
#define ContactShareEnvNote   3216
#define ContactShareOKButton  3217
#define ContactShareCancelButton 3218
#define SketchToolGroup       7

#define TraceForm             2800
#define TraceField            2801
#define TraceAddButton        2802
#define TraceHopList          2803
#define TraceRoundCheck       2804
#define TraceGadget           2805
#define TraceScroll           2806
#define TraceGoButton         2807
#define TraceRouteButton      2808
#define TraceDoneButton       2809
#define TraceForLabel         2810
#define TraceRouteAlert       2811
#define TraceFindButton       2812
#define FindRouteAlert        2813   /* ^1 name, ^2 when it answers */
#define PingAlert             2812

#define StaleAlert            2900
#define StaleConfirmAlert     2901
#define BlockAlert            2902
#define UnblockAlert          2903
#define InboxContactAlert     2904
#define InboxChannelAlert     2905
#define HashtagAlert          2906
#define NoteAlert             2907   /* a plain message with an OK button (^1) */
#define SetClockAlert         2908   /* Set Radio Clock: confirm, with the Visor's time (^1) */
#define DeleteMessageAlert    2909
#define ClearMessagesAlert    2910   /* ^1 how many, ^2 the conversation */
#define BattLowAlert          2911   /* ^1 volts */
#define BattEmptyAlert        2912
#define ContactsFullAlert     2913   /* ^1 how many it holds */
#define AddNodeAlert          2914   /* ^1 name, ^2 type */

#define AutoAddForm           3400
#define AutoAddFirstCheck     3401   /* + VmAutoAdd's kinds bits (protocol2.h), in that order */
#define AutoAddReplaceCheck   3405
#define AutoAddFarTrigger     3406
#define AutoAddFarList        3407
#define AutoAddOKButton       3408
#define AutoAddCancelButton   3409

/* My Position (position.c) */
#define PositionForm          3500
#define PositionLatField      3501
#define PositionLonField      3502
#define PositionShareCheck    3503
#define PositionOKButton      3504
#define PositionCancelButton  3505
#define PositionMapButton     3506

/* Log In (login_form.c) */
#define LoginForm             3600
#define LoginNameLabel        3601
#define LoginPasswordField    3602
#define LoginRememberCheck    3603
#define LoginOKButton         3604
#define LoginCancelButton     3605

/* Battery History (batt_form.c) */
#define BattForm              3700
#define BattDoneButton        3701

/* A song's player (song_form.c) */
#define SongForm              3800
#define SongDoneButton        3801
#define SongPlayButton        3802

#define OfflineSendAlert      2915
#define WaitingAlert          2916
#define WaitingPictureAlert   2917
#define ReactionsWaitAlert    2918   /* ^1 who reacted, ours among them */

#define SmallFontRes          1000
#define LargeFontRes          1001
#define EmojiArtRes           1002
#define FontPreviewForm       1400
#define FontPreviewDoneButton 1401

#endif
