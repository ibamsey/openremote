#!/usr/bin/env python3
import json
import urllib.request

d = json.loads(urllib.request.urlopen("http://localhost:3000/signalk/v1/api/vessels/self").read())
wind = d.get("environment", {}).get("wind", {})
print(json.dumps(wind, indent=2))
