# OSM Editor

This file documents how the built in POI editor of CoMaps works and how changes can be tested.


## Scope
The editor is designed as an offline POI editor that is simple and intuitive to use for people without OSM experience. To prevent vandalism and editing accidents, the functionality is limited, so some features (e.g. `place=*`) can not be added or edited. Moreover, deletions are not possible, and change requests are instead passed on to other OSMers via OSM notes.


## Architecture

Internally, the data traverses through several steps before it is uploaded to the OSM database. Starting from the user interface, the data is propagated to an [`EditableMapObject`](../libs/indexer/editable_map_object.cpp) that represents a POI and stores the data at runtime. When saving the map changes, the state of this `EditableMapObject` is compared to the previous, unedited, state, and the modifications are logged in the [`EditJournal`](../libs/indexer/edit_journal.cpp) of the POI. Additionally, a copy of all `EditJournals` is stored persistently in the `edits.xml` file. After a restart of the app, the persistent `edits.xml` file is used, and the modifications logged in the `EditJournal` are applied to the corresponding `EditableMapObjects`.

Uploading to OSM is initiated when the app transitions from the foreground to the background, internet is available, and you are logged in with an OSM account. First, the most recent state of the POI is downloaded using the OSM API. Then the modifications stored in the `EditJournal` are applied, and a new version of the POI is uploaded to OSM. To generate a human readable changeset comment text for OSM, the changeset comment generator in [changeset_wrapper.cpp](../libs/editor/changeset_wrapper.cpp) is used. It generates comments like, e.g. _"Created a butcher shop; Updated a clothes shop"_.

To configure which POI categories can be added or edited and which details fields (like e.g. `opening_hours`) are shown, the [editor.config](../data/editor.config) file is used.


## Testing

Unlike the `release` and the `test` version of CoMaps, the `debug` version uses a separate OSM API endpoint. So you need to create a separate account at https://master.apis.dev.openstreetmap.org/ to upload changes to the test database, and the OSM login in the CoMaps settings also leads to this server.

The test server database is mostly empty, so you need to copy data over from the real OSM database when you want to test editing of existing features. CoMaps ignores OSM IDs, so when re-creating data on the test server, you just need to place all nodes and ways in almost exactly the same location as they are on OSM (~1m deviation is ok). The easiest way to do this is to use the OSM Carto background layer in the iD editor and trace the geometry from there. Nodes for POIs need to be placed in the center of the OSM Carto icon.

To see the upload status of changes made in the editor, type the [debug command](DEBUG_COMMANDS.md) `?edits` into the search. `?eclear` resets the editor and deletes all map edits locally.

Changesets in which certain operations were performed during uploading are flagged with these tags: `info:feature_close_by=yes`, `info:merged_same_location=yes`, `upload_attempt_error=*`, `info:place_marked_as_disused=yes`, and `info:business_replaced=yes`

When opening a PR, it's recommended to include a link to a changeset in which you tested the changes to help the reviewers.
