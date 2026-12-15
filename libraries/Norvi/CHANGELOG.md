## 1.1.1

- Added `Norvi.watch()` to send a variable on a schedule and when it changes.
- Added `Norvi.alert()` with NORVI_INFO, NORVI_WARN and NORVI_CRITICAL levels.
- Added `Norvi.onCommand()` and `Norvi.setResultMessage()` to receive commands from the cloud.
- Added `Norvi.onSetting()`, `Norvi.setting()` and `Norvi.settingFloat()` to receive settings.
- Added `Norvi.time()`, `Norvi.timeValid()`, `Norvi.connected()` and `Norvi.deviceId()`.
- Added `Norvi.begin(Stream&)` and `Norvi.loop()`.
- `Norvi.publish()` now accepts an optional unit and a JSON object.
- Added the examples AlertExample, CommandExample, PublishExample, SettingExample and WatchExample.
- Removed the PublishJson example (JSON is now part of PublishExample).
- README and library guide rewritten for all functions.

## 1.0.0 - Initial release

- Initial release of the `Norvi.publish()` overloads.
- Added MIT license.
- README updated for NORVI-XN.
