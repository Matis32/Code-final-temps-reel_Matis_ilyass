/* Carrefour ESP32-S3 — page minimale, sans bibliothèques externes. */
(() => {
  'use strict';
  const el = id => document.getElementById(id);
  const BIT = { PA0:1<<0, PA1:1<<1, PA2:1<<2, PA3:1<<3, PA4:1<<4, PA5:1<<5, PA6:1<<6, PA7:1<<7,
                PC0:1<<8, PC1:1<<9, PC2:1<<10, PC3:1<<11, PC4:1<<12, PC5:1<<13, PC6:1<<14 };
  const RED = BIT.PA3 | BIT.PC0 | BIT.PC4;
  const EO = BIT.PA1 | BIT.PC2 | BIT.PC4;
  const NS = BIT.PA3 | BIT.PC0 | BIT.PC6;
  const EO_Y = BIT.PA2 | BIT.PC1 | BIT.PC4;
  const NS_Y = BIT.PA3 | BIT.PC0 | BIT.PC5;
  const names = ['Virage ouest','Voiture nord','Virage est','Voiture sud','Piéton ouest','Piéton nord','Piéton est','Piéton sud'];
  const demo = { queue:[], active:-1, phases:[], index:0, started:0 };
  const isDemo = location.protocol === 'file:' || new URLSearchParams(location.search).get('demo') === '1';
  let live = false;
  let polling = false;
  const has = (mask, bit) => (mask & bit) !== 0;
  function signal(selector,on) { const node = document.querySelector(selector); if(node) node.classList.toggle('on',on); }
  function render(s) {
    const mask = s.mask ?? RED;
    el('phase').textContent = s.phase || 'En attente';
    el('remaining').textContent = s.duration_ms > 0 ? Math.ceil(Math.max(0,s.remaining_ms)/1000) + ' s' : '—';
    el('queue').textContent = String(s.queue_length ?? 0);
    for (const [prefix,red,yellow,green] of [
      ['w',BIT.PA3,BIT.PA2,BIT.PA1], ['e',BIT.PC0,BIT.PC1,BIT.PC2],
      ['n',BIT.PC4,BIT.PC5,BIT.PC6], ['s',BIT.PC4,BIT.PC5,BIT.PC6]
    ]) {
      signal(`[data-lamp="${prefix}-red"]`,has(mask,red));
      signal(`[data-lamp="${prefix}-yellow"]`,has(mask,yellow));
      signal(`[data-lamp="${prefix}-green"]`,has(mask,green));
    }
    signal('[data-arrow="west"]',has(mask,BIT.PA0));
    signal('[data-arrow="east"]',has(mask,BIT.PC3));
    for (const [name,bit] of [['west',BIT.PA4],['north',BIT.PA5],['east',BIT.PA6],['south',BIT.PA7]])
      signal(`[data-ped="${name}"]`,has(mask,bit));
  }
  function connection(mode) {
    live = mode === 'live';
    el('connection').textContent = mode === 'live' ? 'Connecté' : mode === 'demo' ? 'Démo (simulation)' : 'Déconnecté';
    el('connection').className = 'connection ' + mode;
    document.querySelectorAll('.request').forEach(b => b.disabled = mode === 'offline');
    if (mode === 'offline') note('ESP32 indisponible. Vérifiez le Wi-Fi et rechargez la page.',true);
  }
  function note(text,error=false) { el('message').textContent=text; el('message').classList.toggle('error',error); }
  function sequence(id) {
    const step=(mask,seconds,phase)=>({mask,duration_ms:seconds*1000,phase});
    const end=step(RED,1,'TOUS ROUGES');
    if (id===0 || id===2) return [step(RED|BIT.PA0|BIT.PC3,4,'DEUX FLÈCHES'),step(EO,6,'VERT EST-OUEST'),step(EO_Y,2,'JAUNE EST-OUEST'),end];
    if (id===1 || id===3) return [step(NS,6,'VERT NORD-SUD'),step(NS_Y,2,'JAUNE NORD-SUD'),end];
    if (id===4 || id===6) return [step(NS|(id===4?BIT.PA4:BIT.PA6),5,'PIÉTON + VERT NORD-SUD'),step(NS,1,'VERT NORD-SUD'),step(NS_Y,2,'JAUNE NORD-SUD'),end];
    return [step(EO|(id===5?BIT.PA5:BIT.PA7),5,'PIÉTON + VERT EST-OUEST'),step(EO,1,'VERT EST-OUEST'),step(EO_Y,2,'JAUNE EST-OUEST'),end];
  }
  function tickDemo() {
    const now=Date.now();
    if (demo.active === -1 && demo.queue.length) {
      demo.active = demo.queue.shift(); demo.phases = sequence(demo.active); demo.index=0; demo.started=now;
    }
    if (demo.active === -1) { render({mask:RED,phase:'EN ATTENTE',queue_length:0}); return; }
    let step=demo.phases[demo.index];
    if (now-demo.started >= step.duration_ms) {
      demo.index++; demo.started=now;
      if (demo.index >= demo.phases.length) { demo.active=-1; tickDemo(); return; }
      step=demo.phases[demo.index];
    }
    render({ ...step, remaining_ms:Math.max(0,step.duration_ms-(now-demo.started)), queue_length:demo.queue.length });
  }
  async function readLive() {
    if (polling) return; polling=true;
    try {
      const controller = new AbortController();
      const timeout = setTimeout(()=>controller.abort(),1800);
      let response;
      try { response=await fetch('/api/status',{cache:'no-store',signal:controller.signal}); } finally {clearTimeout(timeout);}
      if (!response.ok) throw Error('HTTP '+response.status);
      const state=await response.json();
      if (state.online!==true) throw Error('Réponse invalide');
      if(!live){ connection('live'); note('Demandes transmises à FreeRTOS.'); }
      render(state);
    } catch(e) { if (live || el('connection').textContent!=='Déconnecté') connection('offline'); }
    finally {polling=false;}
  }
  async function request(id) {
    if (isDemo) {
      if (demo.queue.length>=24){note('File de démonstration pleine.',true);return;}
      demo.queue.push(id); note(`PB${id} — ${names[id]} ajouté (simulation).`);tickDemo();return;
    }
    if (!live) return;
    try {
      const res=await fetch('/api/request?id='+id,{method:'POST',cache:'no-store'});
      const body=await res.json();
      if(!res.ok||body.ok!==true) throw Error(body.error||'Demande refusée');
      note(`PB${id} — ${names[id]} envoyé.`);readLive();
    } catch(e) {note('Envoi impossible : '+e.message,true);}
  }
  document.querySelectorAll('.request').forEach(b=>b.addEventListener('click',()=>request(Number(b.dataset.request))));
  if(isDemo) {
    connection('demo');note('Mode démonstration : aucun feu réel n’est commandé.');
    render({mask:RED,phase:'EN ATTENTE',queue_length:0});
    setInterval(tickDemo,160);
  } else {
    connection('offline');readLive();setInterval(readLive,250);
  }
})();
