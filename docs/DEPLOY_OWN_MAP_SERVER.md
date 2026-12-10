# Deploy your maps files server

## Map serving infrastructure overview

By default, when a custom map server is not configured, CoMaps app will first
contact the meta server using an URL built into the app. The meta server
responds with a list of most appropriate map servers to use, which the app then
requests the map files from.

When a custom map server is configured in the settings, the app downloads the
map files from it directly.

Some use cases for running own map server:

- Distributing custom-built map files.
- Distributing map files in a local network to devices with no Internet access.
- Providing increased privacy by distributing the map files to end users from a
  server under our control, so that CoMaps CDN obtains no data about the end
  users.
- Distributing map files to a fork of CoMaps; in this scenario you will also
  want to set up your own meta server and have the app use it by default.

## Deploy a server

This section explains how to deploy your own instance of a CoMaps server with files
from the official CDN. We explain how to deploy with
minimal configuration, but each tool has different options to change server port
or choose maps files that you want to download.

Our community has developed different tools to easily deploy an instance of a CoMaps server:
- [comaps-map-distributor](https://codeberg.org/gedankenstuecke/comaps-map-distributor)
- [comaps-server](https://github.com/myanesp/comaps-server)

### Deploy comaps-map-distributor

Prerequisites
- [python3](https://www.python.org/downloads/) and [pip](https://pypi.org/project/pip/)
- Your server must be accessible from your network

- Launch your terminal
- Run `pip install comaps-map-distributor`
- Launch the tool with this command `comaps-map-distributor download-maps`
- Choose map files you want to download from official CDNs
- Run `comaps-map-distributor serve-maps`
- Go to your mobile device -> CoMaps -> settings -> Advanced -> Custom Maps server
- Edit URL with your URL server and enjoy

### Deploy comaps-server

Prerequisites
- Docker
- Your server must be accessible from your network

#### Docker

- Launch your terminal
- Run ``` docker run -d \
  --name comaps-server \
  --restart unless-stopped \
  -e MAPS=all \ 
  -e OUTPUT_DIR=/maps \
  -p "80:80" \
  ghcr.io/myanesp/comaps-server:latest```
- Go to your mobile device -> CoMaps -> settings -> Advanced -> Custom Maps server
- Edit URL with your URL server and enjoy   

#### Docker compose
- Launch your terminal
- Create a `compose.yml` file with this config and save it:

```services:
  maps-server:
    image: ghcr.io/myanesp/comaps-server
    container_name: comaps-server
    ports:
      - "80:80"
    environment:
      - MAPS=World,WorldCoasts,Spain
      - OUTPUT_DIR=/maps
    volumes:
      - ./maps:/maps
      - TZ=Europe/Madrid
```

- Execute `docker compose up`	  
- Go to your mobile device -> CoMaps -> settings -> Advanced -> Custom Maps server
- Edit URL with your URL server and enjoy   

You can find more details in the [FAQ article](https://www.comaps.app/support/how-can-i-host-a-custom-map-server-for-downloads/) to deploy your own HTTP maps server and find more details [here](https://www.comaps.app/support/how-can-i-set-a-custom-map-server-for-downloads/) about restrictions.

## Set up a meta server

By default, when a custom map server URL is not configured in the app settings,
CoMaps will first contact the meta server under the `METASERVER_URL` address
specified in
[`private.h`](https://codeberg.org/comaps/comaps/src/branch/main/private.h). The
meta server returns a JSON-encoded list of map servers to contact. When
developing a fork of CoMaps and setting up your own map servers, you will want
to have your own servers used by default. Point `METASERVER_URL` to a location
that returns a JSON list of your servers. It can be a static file or a script
inspired by [CoMaps meta
server](https://codeberg.org/comaps/meta-php/src/commit/f3d4f3c997892139c996f5a99ff116c29ec6c200/index.php).
