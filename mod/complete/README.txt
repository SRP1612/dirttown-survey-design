Survey and Design Complete | Dirt Town 0.2.0 (Windows x64)
Includes Dirt Town Mod Loader 4.1.7. Skip the separate loader and S&D plugin.

This edition supports Steam public 27535554 (8bc760ee0dcf) and staging5
27700264 (d92831bb5c11). Keep the same version.dll for either build.
Close Dirt Town and back up saves and S&D data before switching branches.
Check other mods separately. Use the same game build for multiplayer.
On staging5, watch the stock dozer blade directly. The full-down warning
is available on public only.

After launch
Press Ctrl+End on site to check the build. Ctrl+M opens the map.
For a bend in Game stakes, select a corner in Edit. Scroll down in
Point > More tools to Place Curve Stakes. This plants immediately.
Keep the Guide road. Check the new grid, then select the Grading
colour in Dirt Town for Hold Grade. Undo before making another edit.

Install on your own PC
1. Close Dirt Town and extract the ZIP in Downloads (Extract All on Windows).
2. In Steam, right-click Dirt Town > Manage > Browse local files.
3. Updating or already see version.dll? Stop. See Updating below.
   Never overwrite version.dll.
4. Open the extracted folder. Copy ONLY version.dll next to dirttown.exe.
   Leave the ZIP and folder in Downloads. Nothing goes in mods.
5. Linux (Proton) only. In Steam, right-click Dirt Town > Properties >
   General. Under Launch Options, enter
   WINEDLLOVERRIDES="version=n,b" %command%
   Keep existing variables before a single %command% and game arguments
   after it. If WINEDLLOVERRIDES already exists, add version=n,b inside
   the same quotes, separating entries with a semicolon.
6. Load a site and press Ctrl+M to open the map.

Finding F8 debug dumps on Linux (Proton)
Esc > Open Dumps Folder may show a tiny Windows file browser. Note the
ZIP name. In Linux, the C: drive for that copy is under pfx/drive_c.
For the Steam install, use Browse local files as in step 2. Go up two
levels to steamapps and look in compatdata/5275590. A non-Steam shortcut
can use another number. If needed, search your Steam libraries under
steamapps/compatdata for the ZIP name in your Linux file manager.
Inside the numbered folder, open
pfx/drive_c/users/steamuser/AppData/Roaming/Dirt Town/
Choose the account you played on and bookmark its dumps folder.
Keep the ZIP and its filename private. They can include your account ID.

Multiplayer
Each player who wants S&D installs their own copy. Never share version.dll.
For a manual snapshot, the host uses Ctrl+M > File > Export design.
Send only the .sdsync file. Guests use File > Open snapshot on the same
site. Compare Design view MATCH and the revision. Resend after edits.

Survey and Design 1.5.0.0
Press Ctrl+End to check your version and shortcuts.
S&D project sharing starts off. Open Ctrl+M > S&D points > Multiplayer.
Share my project this session shows all your roads, pads and later edits
to every connected S&D player, including those who join later.
Allow P1 to edit approves one player. Allow all connected players to
edit approves the current group. Editors can change unlocked designs,
including road, leg and lane widths. The owner saves and can Undo.
New and returning players need approval. Read BETA.txt before sharing.
Game stakes Auto sync is separate. Back up before joining.
Use a disposable project without private designs.
Tracking is experimental. Turn off Hold Grade before using Ctrl+T
in multiplayer. The blade can move immediately. Try a copy first.
Ctrl+Shift+Home cycles Full, Lite and Minimap only. Ctrl+Home hides or
restores the slip. For experimental Steam auto sync, use the same build
on each PC and choose Game stakes. Check Ctrl+M > File > Auto sync.
Opening or exporting a manual snapshot pauses sync on that PC.
Cycle Ctrl+F2 past Lines only for the centreline and then the
cut/fill ribbon. For the whole site or two points on one open road,
open Ctrl+M > Quantities > Earthwork report.
Check Ground change beyond tolerance in Quantities after a
pass. Then choose Refresh quantities, even if no change was detected.

Guest placement (experimental)
Ask the host to back up the site and agree on a free colour. The host can play
without S&D. Choose Ctrl+M > Game stakes. Turn off File > Auto sync and close
any snapshot. Choose Edit and place one stake. Have the host check it first.
Interrupted moves can duplicate a stake. Ask the host to split roads.
If copies differ, stop and check both PCs before reloading. Never retry blindly.
See KEYS.txt for controls.
Getting Started with short clips, including a turn check:
https://srp1612.github.io/dirttown-survey-design/quick-start.html

Updating or switching editions?
Back up your saves, mod_configs and custom survey folders together.
Close the game. Check version.dll > Properties > Details > Product name.
If unsure who installed it, leave it in place and check the original
download. Move a known S&D DLL outside the game folder before copying
the new one. Follow the old loader's removal steps if switching away
from it. Move any old S&D plugin ZIP or folder out of mods.
Use only one edition. Test a copy of your save before driving.

The F10 machine menu is on by default. If the main menu says "F10 menu off",
close the game, set spawner = true in mod_configs\mod_loader.ini and restart.
Your existing settings and custom menu key still apply.

Uninstall
To remove the loader entirely, first prefix other loader mod folders and
ZIPs in mods with an underscore. Launch once with Complete to clean up
managed copies, then check mods\modloader.log and close the game.
Close Dirt Town and move this edition's version.dll out of the game
folder. Leave mod_configs and your surveys in place.

Dirt Town Mod Loader by veilednet. See licenses and
https://github.com/veilednet/DirtTownModLoader
