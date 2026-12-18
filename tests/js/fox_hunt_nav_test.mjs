/* Reach the Fox Hunt screen the way a reader does: keyboard navigation
 * through the real device.js handlers, against a DOM shim.
 *
 * fox_hunt_test.mjs checks the simulation's logic directly. This checks the
 * wiring, which is a different failure: the screen can be correct and still
 * be unreachable, or render an empty panel because renderFoxHunt was never
 * dispatched. Both defects produce a page that looks fine and does nothing.
 *
 * Run: node tests/js/fox_hunt_nav_test.mjs
 */
const ROOT = new URL('../../', import.meta.url).href;
const { readFileSync } = await import('node:fs');

class ShimNode {
  constructor(tag){this.tagName=tag;this.className='';this.children=[];this._text='';
    this.style={};this.listeners={};this.dataset={};this.classList={
      add:(c)=>{this.className+=` ${c}`;},remove:()=>{},contains:(c)=>this.className.includes(c)};
  }
  set textContent(v){this._text=String(v);this.children=[];}
  get textContent(){return this._text+this.children.map(c=>c.textContent).join('');}
  append(...n){for(const x of n) if(x!=null) this.children.push(x);}
  appendChild(n){this.children.push(n);return n;}
  replaceChildren(...n){this.children=[...n];}
  setAttribute(){} removeAttribute(){} getAttribute(){return null;}
  addEventListener(t,f){(this.listeners[t]||=[]).push(f);}
  querySelector(){return new ShimNode('div');}
  querySelectorAll(){return [];}
  remove(){}
  click(){for(const f of this.listeners.click||[]) f({stopPropagation(){},preventDefault(){}});}
}
const nodes=new Map();
const byId=(id)=>{if(!nodes.has(id))nodes.set(id,new ShimNode('div'));return nodes.get(id);};
const docL={};
globalThis.document={getElementById:byId,createElement:t=>new ShimNode(t),
  createDocumentFragment:()=>new ShimNode('frag'),
  createTextNode:t=>{const n=new ShimNode('#text');n._text=t;return n;},
  addEventListener:(t,f)=>{(docL[t]||=[]).push(f);}};
globalThis.window=globalThis;

const timers=[];
globalThis.setInterval=(fn,ms)=>{timers.push({fn,ms});return timers.length;};
globalThis.clearInterval=()=>{};
const toTimers=[];
globalThis.setTimeout=(fn,ms)=>{toTimers.push(fn);return toTimers.length;};
globalThis.clearTimeout=()=>{};

const { WIFI_PAGES } = await import(`${ROOT}web/device/menu-data.js`);
await import(`${ROOT}web/device/device.js`);

const press=(key)=>{for(const f of docL.keydown||[]) f({key,preventDefault(){}});};

let failures=0;
let checks=0;
const check=(ok,msg)=>{ checks++; if(!ok){console.error('FAIL:',msg);failures++;} };

check(WIFI_PAGES[1].includes('Fox Hunt'),'Fox Hunt is in the WiFi submenu');

// The submenu entry and the dispatch must agree, or the item is a dead button.
const deviceSrc = readFileSync(new URL(`${ROOT}web/device/device.js`, 'file:'), 'utf8');
check(deviceSrc.includes("state.feature === 'Fox Hunt'"),
      'openFeature dispatches to a Fox Hunt renderer');
check(/function renderFoxHunt/.test(deviceSrc), 'renderFoxHunt is defined');
check(deviceSrc.includes("name === 'Fox Hunt'"), 'the hunt timer starts for Fox Hunt');

// Flush the boot sequence: each step schedules the next via setTimeout.
let guard=0;
while(toTimers.length && guard++<64){ const fn=toTimers.shift(); fn(); }


check(toTimers.length === 0, 'boot sequence reaches menu within guard');

// Select WiFi (index 0), then next page.
press('Enter');            // WiFi
press('Tab');              // next page -> page 2
// Move selection to Fox Hunt (index 3 on page 2)
press('ArrowDown');press('ArrowDown');press('ArrowDown');
press('Enter');            // open Fox Hunt

const layer=byId('screen-layer');
const all=[];
(function walk(n){all.push(n);for(const c of n.children)walk(c);})(layer);
const text=all.map(n=>n._text).filter(Boolean).join(' | ');
check(/00:00:5E:00:53:AA/.test(text),'target MAC is rendered');
check(/SIGNAL|SEARCHING|--/.test(text)||all.some(n=>n.className.includes('fox')),
      'fox hunt panel rendered');
check(all.some(n=>n.className.includes('foxhunt')),'foxhunt panel class applied');

// Start the hunt and tick it.
const btns=[];
(function walk2(n){if(n.tagName==='button')btns.push(n);for(const c of n.children)walk2(c);})(layer);
check(btns.length>0,'control buttons present');
const huntTimer=timers.find(t=>t.ms===700);
check(!!huntTimer,'hunt timer registered at 700ms');
if(huntTimer){ huntTimer.fn(); huntTimer.fn(); huntTimer.fn(); }

const layer2=[];
(function walk3(n){layer2.push(n);for(const c of n.children)walk3(c);})(byId('screen-layer'));
const text2=layer2.map(n=>n._text).filter(Boolean).join(' | ');
check(/WARMER|COLDER|HOLDING|SEARCHING/.test(text2),'trend word rendered after ticks');
check(/ch \d+/.test(text2),'channel rendered');
check(/hits \d+/.test(text2),'hit counter rendered');

console.log(failures===0
  ? `OK: ${checks} checks passed (fox hunt navigation)`
  : `${failures} failure(s)`);
process.exit(failures===0?0:1);
