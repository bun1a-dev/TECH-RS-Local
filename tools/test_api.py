#!/usr/bin/env python3
# Sprawdza API modulu oficjalnym klientem ESPHome: build/venv/bin/python tools/test_api.py ADRES
import asyncio,sys
from aioesphomeapi import APIClient
async def m():
    c=APIClient(sys.argv[1],6053,None); await c.connect(login=True); i=await c.device_info(); print('urzadzenie:',i.friendly_name,i.model,i.project_version,i.mac_address)
    e,_=await c.list_entities_services(); n={x.key:x for x in e}; s={}; c.subscribe_states(lambda x:s.__setitem__(x.key,x)); await asyncio.sleep(4)
    for k,x in n.items(): v=s.get(k); print(f"  {type(x).__name__:18} {x.name:28}", '-' if v is None or v.missing_state else (round(v.state,1) if isinstance(v.state,float) else v.state), getattr(x,'unit_of_measurement',''))
    print('encji',len(n),'stanow',len(s)); await c.disconnect()
asyncio.run(asyncio.wait_for(m(),20))
