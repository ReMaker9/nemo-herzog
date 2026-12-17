# Nemo for Linux Mint · Enhancements by ReMaker9

**English** · [Deutsch](README.de.md)

This independent version of [Linux Mint’s Nemo file manager](https://github.com/linuxmint/nemo) is based on **Nemo 6.8.5** for Cinnamon. Type `Cl` to jump to your Clients folder, find a file you opened yesterday, or compare two folders before updating a backup.

![Nemo showing the Office and Backup folders side by side. Report.txt is newer on the left, Clients.txt exists only on the left, and Notes.txt exists only on the right.](docs/screenshots/en/compare.png)

Press <kbd>F3</kbd> to open a second pane. The **Comparison** column shows how the folders differ.

## Install on Linux Mint Cinnamon

Run these commands as your normal desktop user on a fresh installation. If Git is already installed, skip the first line.

```sh
sudo apt update && sudo apt install git
git clone https://github.com/ReMaker9/nemo-herzog.git
cd nemo-herzog
./mint-setup
```

**Log out and back in**, then open **Files**. The setup uses sudo for APT only. It builds this checkout, runs all eight feature test suites and activates the complete edition for your account. The Mint package and Cinnamon desktop stay in place. Existing user launchers are saved under `~/.local/opt/nemo-herzog/originals`. Open windows are left alone.

Run these commands from the checkout to **update**.

```sh
git pull --ff-only
./mint-setup nemo
```

To **restore your previous launchers**, run `./mint-setup nemo --remove`. Settings, history and APT packages are kept. Log out and back in after switching versions.

`./mint-setup --list` lists the available programs. Currently the only entry is Nemo. Running without a program installs all listed programs. Use `./mint-setup nemo --no-apt` if the build dependencies are already available. To add another program, register its name in [mint-setup](mint-setup) and add a matching installer alongside [setup/nemo.py](setup/nemo.py).

## What’s new

| Feature | Try it |
| --- | --- |
| [Type to select](#type-to-select) | Type the first few letters of a name. Repeat them to select the next match. |
| [Views and zoom](#views-and-zoom) | Hold <kbd>Ctrl</kbd> and turn the mouse wheel. |
| [File groups](#file-groups) | Open **View → Group by**. |
| [Recently Used](#recently-used) | Click the clock in the sidebar. |
| [Installed programs](#installed-programs) | Open **Programs** in the sidebar and double-click a launcher. |
| [Programs and installers](#programs-and-installers) | Double-click an EXE, a script, or a software package. |
| [Network](#network) | Open **Network** in the sidebar and click **ⓘ**. |
| [Folder comparison and synchronization](#folder-comparison-and-synchronization) | Press <kbd>F3</kbd> and open a different folder in each pane. |

Expand the sections below for more screenshots and settings. The screenshots use sample files and simulated network devices.

## Type to select

Click in the file pane and start typing. Nemo selects the first matching name and keeps the rest of the folder visible. It checks folders first, then files, and ignores case.

| Type | Selected item in the example |
| --- | --- |
| `C` | **Cards**, the first folder starting with C |
| `Cl` | The **Clients** folder |
| `ClCl` | **ClientList.ods**, the next match |
| `ClClCl` | **Clients.txt** |

![Typing Cl selects the Clients folder while the entire file list stays visible.](docs/screenshots/en/typing-cl.png)

<details>
<summary>Cycle through matches and adjust the typing delay</summary>

**First match** · Type `C` to select Cards.

![Cards selected in List View.](docs/screenshots/en/typing-c.png)

**Next match** · Type `Cl` twice in quick succession to move from the Clients folder to ClientList.ods.

![The selection has moved to ClientList.ods.](docs/screenshots/en/typing-next.png)

Under **Edit → Preferences → Behavior**, set **Maximum pause between keys**. The default is **350 ms**. You can choose any value from 50 to 5,000 ms. Turn off **Select items by typing the start of their names** to filter the view as you type.

![Behavior preferences with a 350 ms typing delay and a 14-day history.](docs/screenshots/en/prefs-behavior.png)

</details>

## Views and zoom

Choose **Edit → Preferences → Views → Icons in Nemo** to change the icon theme immediately in Nemo windows. Cinnamon and the desktop icons keep their own theme. Choose **Use desktop icons** to follow Cinnamon again.

To add another theme, click **Open Icons Folder**. Extract the theme into its own subfolder, for example `MyTheme/index.theme` alongside its icon directories. Close and reopen Preferences to select the new theme.

Hold **Ctrl** and scroll up to move through the zoom levels in **List View**, **Compact View**, and **Icon View**. Scroll down to reverse the sequence. Scrolling without Ctrl moves through the folder as usual.

Under **Edit → Preferences → Views → Choose views and sizes…**, choose from **21 zoom levels** across the three views. Click a view name to toggle the entire row. For example, clear Compact View to go straight from the list to icons.

![A grid with seven zoom levels for each view, ranging from 33% to 400%.](docs/screenshots/en/zoom-levels.png)

<details>
<summary>See the same folder in all three views</summary>

**List View** puts size, type, and modification date in columns.

![Projects in List View.](docs/screenshots/en/wheel-list.png)

**Compact View** fills each column from top to bottom.

![Projects in Compact View.](docs/screenshots/en/wheel-compact.png)

**Icon View** arranges files and folders in a grid.

![Projects in Icon View.](docs/screenshots/en/wheel-icons.png)

View switching is on by default. Turn off **Switch views when zooming with Ctrl + mouse wheel** to keep zooming within the current view.

![View preferences showing the switch and the button for choosing zoom levels.](docs/screenshots/en/prefs-views.png)

</details>

## File groups

Open **View → Group by** or right-click an empty area of the folder. Group items by **modification date, creation date, file type, size, first letter**, or **extension**. You can reverse the group order while keeping the same sort order inside each group.

![List View with separate headings for folders, images, documents, spreadsheets, and PDFs.](docs/screenshots/en/groups-type.png)

<details>
<summary>Collapse groups, use the keyboard, and save settings per folder</summary>

Click a heading to expand or collapse its group. Press **Ctrl + Shift + ↑/↓** to move between headings and **Enter** or **Space** to toggle the focused group. **Ctrl + A** selects only visible items.

![Collapsed groups show the number of items in each group.](docs/screenshots/en/groups-collapsed.png)

Group by **modification date** to find files you worked on today.

![The Projects folder grouped by modification date.](docs/screenshots/en/groups-date.png)

Groups also work in **Icon View** and **Compact View**.

![Large icons under file type headings.](docs/screenshots/en/groups-icons.png)

![Files grouped by type in Compact View.](docs/screenshots/en/groups-compact.png)

Under **Edit → Preferences → Views → Grouping**, choose the default for new folders. You can show item counts and have Nemo remember each folder’s grouping and which groups were open.

![Grouping preferences for new folders, item counts, and saved expansion state.](docs/screenshots/en/prefs-groups.png)

[Detailed grouping guide in German](docs/file-grouping.md)

</details>

## Recently Used

Icon View shows thumbnails for local files such as PNG images and PDFs using the original files’ preview settings. Your chosen sort order is preserved.

Enable **Edit → Preferences → Behavior → Open Recently Used on startup** to see your personal Nemo history when launching without a location. This pauses tab restoration until you turn the option off. Opening a specific folder or choosing the **Home** launcher action still opens that location.

Click the clock in the sidebar to open your history in the current tab. Sort by **Last opened** to see the newest items first, with files and folders together. **Location** distinguishes files with the same name. Nemo remembers your view, visible columns, and optional grouping.

![Recently Used with two copies of Quote.txt in different locations, timestamps, and file sizes.](docs/screenshots/en/recent-all.png)

**All**, **Folders**, and **Files** use your personal Nemo history. **System-wide** shows the desktop history shared by applications in your user account when that service is available. Each tab and each pane remembers its own filter.

<details>
<summary>Explore the filters, grouping, and history controls</summary>

**Folders** shows the folders you visited.

![Recently visited folders.](docs/screenshots/en/recent-folders.png)

**Files** shows files you opened in Nemo.

![Recently opened files.](docs/screenshots/en/recent-files.png)

**System-wide** includes items reported by other applications.

![Desktop history in the dark theme.](docs/screenshots/en/recent-system-wide.png)

**Grouped history** retains its layout when you leave and return.

![Recently Used with expanded date groups.](docs/screenshots/en/recent-grouped.png)

Under **Edit → Preferences → Behavior**, choose how long Nemo should keep your history. The default is **14 days**, adjustable from 1 to 365 days. Nemo respects the desktop’s privacy setting.

Use **Open Location** to find the original. **Remove from History** and the **Delete** key remove the history entry. The original file or folder stays in place.

![The context menu offers Open Location and Remove from History.](docs/screenshots/en/recent-menu.png)

**Clear Displayed History** applies to the selected filter. Check the confirmation carefully when using **System-wide**, since other applications share that history.

![Nemo asks for confirmation before clearing the personal history.](docs/screenshots/en/recent-clear.png)

[History filters, storage, and privacy in German](docs/recent-filters.md)

</details>

## Installed programs

**Programs** in the sidebar shows the launchers visible in your desktop session, with their icons. Double-click a launcher to start it. Steam is included, while individual Steam game shortcuts are filtered out. To hide the sidebar entry, clear **Edit → Preferences → Views → Show Programs in the sidebar**.

The default grouping is **Program category**. **System Programs** includes system tools and settings, including Mint and Cinnamon utilities. Use **View → Group by** to switch to another grouping such as the first letter. Optional size and date columns refer to the launcher file.

**Right-click → Properties** or **Alt + Enter** shows the menu entry path, executable and launch command. Nemo detects Flatpak, Snap and AppImage launchers and uses `dpkg-query` to identify Debian packages. Package ownership alone cannot distinguish between Software Manager, APT and a local installer. Unidentified sources are marked **Unknown**.

## Programs and installers

Double-click a local **EXE file** to choose how to open it. Nemo offers Wine when it finds it on your system, even if the desktop has no Wine entry for EXE files. Other suggestions depend on the applications registered for the file type. Use **Choose another application…** to see more options.

![A Windows program can be opened with Wine, Archive Manager, or another application.](docs/screenshots/en/open-windows.png)

**Only run programs and installers from sources you trust.** The presence of an application in the list does not guarantee that it can run a particular file.

<details>
<summary>Windows installers, Linux packages, AppImages, and native programs</summary>

**Windows Installer packages (.msi)** · If Wine is installed, choose **Install with Wine…** to start the installer.

![Wine offered for an MSI package.](docs/screenshots/en/open-msi.png)

**Debian packages (.deb)** · Open the package in your software installer to review it before installation. The available choices for RPM, Flatpak, and Flatpakref files also depend on the applications installed on your system.

![A DEB file with Package Installer and Archive Manager as options.](docs/screenshots/en/open-deb.png)

**AppImages** · If the file lacks execute permission and you can change its permissions, choose **Make executable and run**. Nemo adds execute permission for the file owner only.

![An AppImage with the Make executable and run action.](docs/screenshots/en/open-appimage.png)

**Native Linux programs** · Run the program directly or start it in a terminal.

![A Linux executable with Run and Run in Terminal actions.](docs/screenshots/en/open-linux.png)

</details>

<details>
<summary>Open shell scripts and PHP files, or remember a preferred editor</summary>

**Shell scripts without execute permission** · Inspect the script in an editor first. Nemo changes the permission only when you select **Make executable and run**.

![A shell script can be viewed in Text Editor or made executable.](docs/screenshots/en/open-script.png)

**Executable shell scripts** · Choose **Run in Terminal** to see the program’s output.

![An executable shell script with editor, terminal, and direct launch options.](docs/screenshots/en/open-terminal.png)

**Executable text files** · With **Ask each time** selected, choose an editor for a file type such as PHP. Check **Always open files of this type this way** and click the button bearing the editor’s name. This saves the editor choice. It never authorizes automatic execution.

![A PHP file with Text Editor selected and the option to remember that choice checked.](docs/screenshots/en/open-php.png)

Under **Edit → Preferences → Behavior → Executable Text Files**, change or reset an individual association, or reset them all.

![Saved PHP and Python editor choices with Change and Reset buttons.](docs/screenshots/en/prefs-viewers.png)

</details>

## Network

Open **Network** to see devices and their file services. Double-click a device with one service to open it directly. If a device offers several services, Nemo lists them in the current tab. Press **F5** to refresh.

![Network showing four simulated devices, six services, and the information button in the upper right.](docs/screenshots/en/network.png)

To enable **Classic Windows browsing**, click **ⓘ** in the upper right, then **Enable** next to the setting. This changes how applications using GVfs display SMB devices for your account. It does not enable SMB1.

<details>
<summary>Explore device services and the network sidebar</summary>

**Multiple services on one device**

![The simulated DiskStation offers FTP, SFTP, and SMB.](docs/screenshots/en/network-services.png)

**Devices in the sidebar** · Enable this under **Edit → Preferences → Network**.

![Discovered devices listed in the sidebar and in the main pane.](docs/screenshots/en/network-sidebar.png)

![The same network sidebar in the dark theme.](docs/screenshots/en/network-dark.png)

</details>

<details>
<summary>Check network support, toggle SMB browsing, and search trusted networks</summary>

**Network Support** checks Windows file sharing, device discovery, and local network services. The classic browsing button appears when SMB is supported and the desktop setting is writable.

![Network Support showing Classic Windows browsing as disabled, with an Enable button.](docs/screenshots/en/network-diagnostics.png)

You can turn browsing off again in the same place. Windows device discovery through WS-Discovery has its own status.

![Classic Windows browsing is available, with a Disable button.](docs/screenshots/en/network-enabled.png)

If a component such as **wsdd** or **Avahi** is missing, Nemo can help you install it. It asks for confirmation before opening your software manager.

![A confirmation dialog for the missing wsdd component.](docs/screenshots/en/network-install.png)

**Extended Search** checks for possible file services on a selected local network. Only search networks you have permission to check. To repeat the search automatically, explicitly ask Nemo to remember that network.

![Extended Search with a test network selected and automatic searches turned off.](docs/screenshots/en/network-search.png)

Use **Edit → Preferences → Network** to manage discovery, notices, device information, saved connections, and trusted networks.

![Network preferences with controls for trusted networks and diagnostics.](docs/screenshots/en/network-prefs.png)

[Network services, troubleshooting, and discovery limits in German](docs/network.md)

</details>

## Folder comparison and synchronization

1. Press **F3** and open a different folder in each pane.
2. Click **Compare Folders**. Click the summary to see the detailed results.
3. Select **Synchronize Folders…**, choose a direction, and click **Preview Changes**.
4. Review the proposed actions. Click **Synchronize Selected** to start the transfer.

![The preview selects two transfers and skips the unchanged file and the notes found only on the right.](docs/screenshots/en/sync-preview.png)

In this example, Nemo updates `Report.txt` and copies `Clients.txt` to the right. It leaves `Notes.txt` in place. Comparison uses GIO. Transfers require **rsync** and folders accessible through local filesystem paths.

<details>
<summary>Review differences, choose a direction, resolve conflicts, and control deletions</summary>

**Quick and exact comparisons** · Matching sizes and timestamps yield **Probably identical**. Select **Compare file contents exactly** to check the contents.

![Detailed results with relative paths, sizes, timestamps, and comparison status.](docs/screenshots/en/compare-details.png)

**Direction** · Copy from left to right, from right to left, or in both directions. Use exclusion patterns such as `*.tmp` or `.git/` to skip specific items.

![Options for a left-to-right sync.](docs/screenshots/en/sync-options.png)

**Conflicts** · Choose one version, skip the item, or select **Keep both**. For two different versions of a file, Nemo keeps the originals and creates additional copies with `.left` and `.right` suffixes.

![A selected conflict in Report.txt with buttons to use either version, keep both, or skip it.](docs/screenshots/en/sync-conflict.png)

**Deletion is off by default.** It is available only for one-way transfers. Deleting selected destination files is permanent and requires a second confirmation.

![Nemo asks before permanently deleting two selected files.](docs/screenshots/en/sync-confirm.png)

After a transfer, Nemo reports how many operations completed.

![Two operations completed successfully.](docs/screenshots/en/sync-result.png)

Under **Edit → Preferences → Comparison**, set defaults for subfolders, file contents, hidden files, highlighting, and exclusions.

![Folder comparison preferences.](docs/screenshots/en/prefs-compare.png)

[Detailed comparison and synchronization guide in German](docs/compare-folders.md)

</details>

## Project and tests

This edition is developed independently of Linux Mint. It includes changes to the file manager and preferences, German translations, and automated tests. The screenshots were taken on Linux Mint 22.3 with Cinnamon. Available applications and network services vary by system.

The complete edition includes **39 tests in ten groups**. Some tests require a graphical session. To run them in a configured Meson build directory named `build`, use the following command.

```sh
meson test -C build --print-errorlogs \
  Typeahead "Scroll views" Grouping "Nemo history" \
  "Text viewers" Programs Applications Network Compare Canvas
```

For a separate graphical regression test, run `test/test-icon-reload.sh build` with Xvfb, xauth, xdotool and dbus-run-session installed. It exercises renaming during a burst of file changes and rectangle selection while new icons appear. The test uses a temporary profile and a private display.

The original licenses apply. See [COPYING](COPYING), [COPYING.LIB](COPYING.LIB), [COPYING.EXTENSIONS](COPYING.EXTENSIONS), and [COPYING-DOCS](COPYING-DOCS).

<details>
<summary>Original README · Linux Mint Nemo (English)</summary>

![Linux Mint upstream build](https://github.com/linuxmint/nemo/actions/workflows/build.yml/badge.svg)

### Nemo
Nemo is a free and open-source software and official file manager of the Cinnamon desktop environment.
It is a fork of GNOME Files (formerly named Nautilus).

Nemo also manages the Cinnamon desktop.
Since Cinnamon 6.0 (Mint 21.3), users can enhance their own Nemo with Spices named Actions.


### History
Nemo started as a fork of the GNOME file manager Nautilus v3.4. Version 1.0.0 was released in July 2012 along with version 1.6 of Cinnamon,
reaching version 1.1.2 in November 2012.

Developer Gwendal Le Bihan named the project "nemo" after Jules Verne's famous character Captain Nemo, who is the captain of the Nautilus.

### Features
Nemo v1.0.0 had the following features as described by the developers:
1. Ability to SSH into remote servers
2. Native support for FTP (File Transfer Protocol) and MTP (Media Transfer Protocol)
3. All the features Nautilus 3.4 had and which are missing in Nautilus 3.6 (all desktop icons, compact view, etc.)
4. Open in terminal (integral part of Nemo)
5. Open as root (integral part of Nemo)
6. Uses GVfs and GIO
7. File operations progress information (when copying or moving files, one can see the percentage and information about the operation on the window title and so also in the window list)
8. Proper GTK bookmarks management
9. Full navigation options (back, forward, up, refresh)
10. Ability to toggle between the path entry and the path breadcrumb widgets
11. Many more configuration options

</details>
