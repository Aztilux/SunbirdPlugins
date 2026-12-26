# Azti's Sunbird Plugins

Install Azti's plugins from one [Sunbird](https://sunbird.tools/) repository.

1. Open **Discord → Settings → Sunbird** and add a plugin repository.
2. Paste the catalog URL below.
3. Choose the plugins you want and review their permissions before enabling them.

```text
https://raw.githubusercontent.com/Aztilux/SunbirdPlugins/main/external.json
```

## Maintaining the catalog

Edit [external.json](external.json) to add or update a plugin. Copy its entry from the plugin's release, including the versioned download URL and SHA-256 hash.

The [Check catalog](.github/workflows/check-catalog.yml) workflow runs on every change and once a day. It fails if the file is invalid, a download or hash is wrong, or a plugin has a newer release than the one listed. It only reports problems, so you still make each update by hand. When you add a plugin, also add its repository to `REPOS` in [scripts/check-catalog.js](scripts/check-catalog.js).
