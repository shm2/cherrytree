# User SVG icons (custom Windows build)

The Windows GTK3 build discovers custom SVGs at startup from:

    %APPDATA%\cherrytree\custom-icons\

The directory is created automatically. Copy ordinary, valid SVG files directly into it
(not subfolders), then fully quit and restart CherryTree. In **Change Node Properties**
enable **Use Selected Icon** to choose the custom icon near the end of the picker.
The **Preferences > Tree** default icon picker also includes discovered SVG files.

The built-in icon list, including the Terraform icon in this fork, is unchanged.
No new build is needed to add more SVGs after this feature is compiled.

## Persistent assignment

* File names identify icons. Keep a file's name unchanged when replacing its artwork.
* Valid SVG files up to 8 MiB are accepted, including spaces and Unicode names.
* The registry uses IDs 32768–65535, within the existing unsigned 16-bit node field.
* The file icon-registry.tsv is versioned internally and generated automatically.
  Never edit or delete it if notes already refer to custom icons.
* Removing a file removes it from the picker; its ID stays reserved. Assigned
  nodes display the no-icon fallback until that same filename is restored.
  Renaming a file creates a new ID. Reintroducing its old filename restores its old ID.
* Back up the entire custom-icons folder (including icon-registry.tsv) with your
  documents. When transferring notes to another machine, copy the registry and
  SVGs together before opening the notes, using the same customized build.
  A stock CherryTree installation does not know these custom IDs. Never merge
  independently generated registries by hand.
* The hidden .ct-icon-cache subdirectory is generated from the SVGs and may be
  regenerated; do not put original artwork there.
* A malformed registry is not silently replaced. Restore a known-good copy.
  If a crash leaves a stale .registry-lock directory, close every CherryTree
  instance first, then remove only that empty lock directory and relaunch.

SVG and registry processing runs on startup, not on every edit; restart after
adding, changing, or deleting an SVG. The feature is enabled in the GTK3 build;
GTK4 remains on its existing stock-icon implementation.
