#!/usr/bin/env python3
# Mala proba sterowania: test_ster.py ADRES "Nazwa strefy" 21.6|auto|off|heat
import asyncio,sys
from aioesphomeapi import APIClient,ClimateMode
async def m():
    c=APIClient(sys.argv[1],6053,None); await c.connect(login=True); e,_=await c.list_entities_services(); k=[x for x in e if type(x).__name__=='ClimateInfo']; print('termostaty:',[x.name for x in k])
    if len(sys.argv)<4: await c.disconnect(); return
    z=next(x for x in k if x.name==sys.argv[2]); t0=asyncio.get_event_loop().time(); st=[]
    def s(x):
        if x.key==z.key: st.append(x); print(f"  +{asyncio.get_event_loop().time()-t0:4.1f}s tryb {x.mode.name} zadana {x.target_temperature:.1f} teraz {x.current_temperature:.1f} {x.action.name}")
    c.subscribe_states(s); await asyncio.sleep(1.5); a=sys.argv[3]; print('wysylam',a)
    if a in('auto','off','heat'): c.climate_command(z.key,mode={'auto':ClimateMode.AUTO,'off':ClimateMode.OFF,'heat':ClimateMode.HEAT}[a])
    else: c.climate_command(z.key,target_temperature=float(a))
    await asyncio.sleep(12); await c.disconnect()
asyncio.run(asyncio.wait_for(m(),25))
