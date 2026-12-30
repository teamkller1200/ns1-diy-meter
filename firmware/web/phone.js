// メーターのスマホ画面。つなぎ方は知らない: 送る関数をもらい、届いた文字をfeed()で受け取る。
// 試運転ページでは中のプログラムと、phone.htmlではBluetoothとつなぐ。
function NS1Phone(root,send){
'use strict';
const css=`
.ph{--bg:light-dark(#ecebe6,#101112);--card:light-dark(#fff,#1b1d1f);--ink:light-dark(#17181a,#f1f0ec);--sub:light-dark(#5a5c60,#a9abae);--line:light-dark(#cfcec8,#34373a);--hot:light-dark(#d63f08,#ff6a2b);--sel:light-dark(#f6d9cb,#40261a);--red:light-dark(#b3180f,#ff6b5e);--good:light-dark(#157a3a,#4cc77a);
background:var(--bg);color:var(--ink);font:18px/1.45 "Hiragino Sans","Noto Sans JP",system-ui,sans-serif;display:grid;gap:12px;align-content:start}
.ph *{box-sizing:border-box;min-width:0}.ph [hidden]{display:none!important}
.ph section{background:var(--card);border-radius:16px;padding:16px;display:grid;gap:12px}
.ph h2{font-size:18px;line-height:1.2;margin:0}.ph p{margin:0}.ph .s{font-size:15px;color:var(--sub)}
.ph .n{font-variant-numeric:tabular-nums;font-weight:700}
.ph button{font:inherit;font-weight:700;color:inherit;min-height:72px;padding:8px 14px;border:2px solid var(--line);border-radius:14px;background:var(--card);cursor:pointer;touch-action:manipulation;user-select:none;-webkit-user-select:none}
.ph button:active:not(:disabled){background:var(--sel);border-color:var(--hot)}
.ph button:disabled{opacity:.45;cursor:default}.ph button[aria-pressed=true],.ph .st .ok{background:var(--hot);border-color:var(--hot);color:light-dark(#fff,#120600)}
.ph :focus-visible{outline:3px solid var(--hot);outline-offset:2px}
.ph .seg{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:10px}.ph .seg button{padding:8px 4px}
.ph .two{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.ph .big{font-size:34px;line-height:1.1;white-space:nowrap}.ph .row{display:flex;justify-content:space-between;align-items:center;gap:12px}
.ph ol{list-style:none;margin:0;padding:0;display:grid}.ph li,.ph .pk{display:grid;grid-template-columns:1fr auto 76px;gap:12px;align-items:center;padding:6px 0;border-top:1px solid var(--line)}
.ph .pk>span{white-space:nowrap}.ph li b{font-size:24px;white-space:nowrap}.ph .pk b{font-size:clamp(19px,5.5vw,24px);white-space:nowrap}.ph li button,.ph .pk button{min-height:64px;padding:4px;font-size:15px}.ph .best b{color:var(--good)}
.ph dl{display:grid;grid-template-columns:auto 1fr;gap:6px 16px;margin:0}.ph dt{color:var(--sub)}.ph dd{margin:0;text-align:right;font-weight:700;font-variant-numeric:tabular-nums}
.ph details>div{display:grid;gap:14px;margin-top:14px}.ph summary{font-weight:700;min-height:64px;display:flex;align-items:center;cursor:pointer}
.ph summary::after{content:"開く";margin-left:auto;color:var(--sub);font-weight:400;font-size:15px}.ph details[open] summary::after{content:"閉じる"}
.ph .st{display:grid;grid-template-columns:72px 1fr 72px;gap:8px;align-items:center}.ph .st .ed{display:grid;align-content:center;justify-items:center;line-height:1.2}.ph .st .ed>span{font-size:15px;font-weight:400;color:var(--sub)}.ph .st form{margin:0;position:relative}.ph .st form>span{position:absolute;inset:6px 0 auto;text-align:center;font-size:14px;line-height:1.3;color:var(--sub);pointer-events:none}.ph .st input{text-align:center;padding-top:26px}.ph .st button[data-x]{padding:4px 2px;font-size:15px}
.ph input{font:inherit;color:inherit;background:var(--bg);border:2px solid var(--line);border-radius:14px;min-height:72px;padding:8px 12px;width:100%}
.ph .tr{display:grid;justify-items:center;align-content:center;gap:1px;padding:4px 4px;line-height:1.2}.ph .tr span,.ph .tr i{font-size:13px;font-style:normal;font-weight:400;color:var(--sub)}.ph .tr span{letter-spacing:-.02em;white-space:nowrap}.ph .tr b{font-size:clamp(15px,4.3vw,20px);line-height:1.1;white-space:nowrap}.ph .tr small{font-size:12px;margin-left:1px}.ph .tr i{font-weight:700;color:inherit}.ph .trs{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:10px}.ph .trs .tr{padding:4px 1px}.ph .trs .tr i{white-space:nowrap;letter-spacing:-.03em}.ph button[data-h],.ph button[data-h]:active{background:var(--red);border-color:var(--red);color:light-dark(#fff,#1b0502)}.ph .tr[data-h] span{color:inherit;font-weight:700}.ph .tr i:empty{display:none}.ph [data-k=tinfo] .s{font-size:13px;letter-spacing:-.02em;white-space:nowrap}
.ph .msg{padding:12px 14px;border-radius:14px;background:var(--sel);outline:2px solid var(--red)}
@media(max-width:480px){.ph .big{font-size:28px}}`;
const FAULT={128:'コンデンサの電圧が高すぎて昇圧を止めた',1024:'サイリスタが切れず充電できない',1:'走行中にピックアップの信号が切れた',16:'12Vが低いので点火を止めている',8:'使用中のカーブが壊れて見本に替わった',4:'保存データが壊れていた',64:'割り込みが遅れて点火を1回やめた',2:'点火の基準がノイズで乱れた',512:'後から来るパルス(D7)が来ていない',256:'停止入力が入っている',32:'電源が切れずに再起動した'};
const STATE=['停止','同期待ち','始動','運転中','ピックアップの信号切れ'];
const ERR={1:'命令の形が違う',3:'入れられる範囲の外',5:'走行中は変えられない',11:'メーターが知らない命令'};
// 番号, 名前, 単位, 刻み, 下限, 上限, 小数
const SET=[[3,'シフト表示の始まり','回転',100,1000,11800,0],[4,'シフト表示の点滅','回転',100,2200,13000,0],[5,'水温の警告','℃',1,80,118,0],[6,'電圧が低い警告','V',1,90,130,1],[7,'電圧が高い警告','V',1,140,159,1],[9,'車輪1回転のパルス数','個',1,0,36,0],[8,'車輪1回転の距離','mm',5,1000,2500,0],[13,'満タンで走る距離','km',5,30,400,0],[11,'前スプロケット','丁',1,10,20,0],[12,'後ろスプロケット','丁',1,30,55,0]];
root.classList.add('ph');
root.innerHTML=`<style>${css}</style>
<div class="msg" role="alert" data-k="msg" hidden></div>
<p data-k="run" hidden>走行中は、表示と明るさだけ変えられます。</p>
<section><div data-k="odob"><p class="s">オド</p><p class="n big"><span data-k="odo">--</span><small> km</small></p></div>
<div class="trs" data-k="trips"><button class="tr" data-k="ta" data-r="Aと給油を戻す" aria-description="2回押すとトリップAと給油までの距離を戻す"><span>トリップA</span><b class="n"><em data-k="trip" style="font-style:normal">--</em><small>km</small></b><i></i></button><button class="tr" data-k="tb" data-r="0に戻す" aria-description="2回押すと0に戻す" hidden><span>トリップB</span><b class="n"><em data-k="tripb" style="font-style:normal">--</em><small>km</small></b><i></i></button><button class="tr" data-k="fuel" data-r="満タン・Aも0" aria-description="2回押すと満タンとトリップAを0に戻す"><span>給油まで</span><b class="n"><em data-k="left" style="font-style:normal">--</em><small>km</small></b><i></i></button></div>
<div class="two" data-k="tinfo"><div><p class="s">Aの平均速度と走行時間</p><p class="n"><b data-k="avg">--</b> km/h<br><b data-k="tm">--</b></p></div><div data-k="tib" hidden><p class="s">Bの平均速度と走行時間</p><p class="n"><b data-k="avgb">--</b> km/h<br><b data-k="tmb">--</b></p></div></div></section>
<section><h2>記録</h2><p data-k="runs" role="status">--</p><div class="pk" data-k="pk"><span>最高回転</span><b class="n" data-k="peak">--</b><button data-k="preset" aria-label="最高回転を消す">消す</button></div><ol data-k="list"></ol><button data-k="clear" hidden>記録を全部消す</button></section>
<section><h2>CDI</h2><p data-k="cst" class="s">CDIの報告を待っています。</p><dl data-k="cdi" hidden></dl></section>
<section><h2>メーターの表示</h2><div class="two" data-k="lay"><button data-v="1">標準</button><button data-v="3">スポーツ</button><button data-v="0">数字一覧</button><button data-v="2">CDI</button></div>
<h2>明るさ</h2><div class="seg" data-k="dim"><button data-v="0">自動</button><button data-v="1">昼</button><button data-v="2">夜</button></div></section>
<section><details><summary>設定</summary><div><p class="s" data-k="lock"></p><div data-k="set" style="display:grid;gap:12px"></div>
<form data-k="odof" style="display:grid;gap:8px"><label for="ns1odo" data-k="odol">オド（km）</label><div style="display:grid;grid-template-columns:1fr auto;gap:10px"><input id="ns1odo" data-k="odoi" inputmode="decimal" autocomplete="off"><button data-k="odogo" style="min-width:140px">合わせる</button></div></form></div></details></section>`;
const $=k=>root.querySelector(`[data-k="${k}"]`);
const crc=s=>{let c=0xFFFF;for(let j=0;j<s.length;j++){c^=s.charCodeAt(j)<<8;for(let i=0;i<8;i++)c=c&0x8000?(c<<1^0x1021)&0xFFFF:c<<1&0xFFFF}return c.toString(16).toUpperCase().padStart(4,'0')};
let on=false,d=null,cfg=null,recs=[],cdi=null,cdiAt=0,lastAt=0,sig='',buf='',rid=0,epoch=0,shown='',stalled=false,opening=false,openFailAt=0,disarm=()=>{},sq=Promise.resolve();
const wait=new Map();let chain=Promise.resolve();
const say=t=>{$('msg').textContent=t;$('msg').hidden=!t};
const lim=(k,q)=>[k===4?Math.max(q[4],cfg[3]+1200):q[4],k===3?cfg[4]-1200:q[5]];
function ask(cmd,...a){                              // 返事が来るまで次を送らない。来なければ同じものを送り直す
  const ep=epoch,run=async()=>{for(let k=0;k<3;k++){
    if(ep!==epoch||!on)throw Error('接続が切れた');
    const id=String(rid=rid%65000+1),s=[cmd,id,...a].join(',');
    let t=0,done=false,res;
    const p=new Promise(r=>{res=r;wait.set(id,f=>{done=true;clearTimeout(t);r(f)})});
    try{await send('$'+s+'*'+crc(s)+'\n')}catch(e){clearTimeout(t);wait.delete(id);throw e}
    if(!done)t=setTimeout(()=>{if(wait.delete(id)){done=true;res(null)}},1200);
    const f=await p;
    if(f){if(f[0]==='ME')throw Error(ERR[f[2]]||'理由'+f[2]);return f}}
    throw Error('メーターから返事がない')};
  const r=chain.then(run);chain=r.catch(()=>{});return r}
function feed(t){buf+=t;let i;while((i=buf.indexOf('\n'))>=0){const m=/\$([^$*]*)\*([0-9A-F]{4})\r?$/.exec(buf.slice(0,i));buf=buf.slice(i+1);if(m&&crc(m[1])===m[2])got(m[1].split(','))}if(buf.length>4000)buf=''}
function got(f){
  if(f[0]==='MD'){const n=f.slice(2).map(Number);d={v:n[0],odo:n[1],trip:n[2],peak:n[3],st:n[4],ms:n[5],nrun:n[6],top:n[7],lay:n[8],dim:n[9],clk:n[10],avg:n[11],tm:n[12],left:n[13],trb:n[15],avb:n[16],tmb:n[17]};lastAt=performance.now();
    if(stalled){stalled=false;say('');if(on&&!opening)open(true)}
    else if(on&&!cfg&&!opening&&performance.now()-openFailAt>=5000)open(true);
    status();const k=d.nrun+'/'+d.top;if(cfg&&k!==sig){sig=k;readRuns()}return}
  if(f[0]==='T'){cdi={rpm:+f[2],adv:+f[3],slot:+f[4],st:+f[5],fault:parseInt(f[6],16),bat:+f[7],cap:+f[8],miss:+f[9],noise:+f[10]};cdiAt=performance.now();return}
  if(f[0][0]!=='M')return;
  const w=wait.get(f[1]);if(w){wait.delete(f[1]);w(f)}
}
async function open(retry){                              // つながった直後に呼ぶ
  if(retry&&opening)return;
  const ep=++epoch;on=true;opening=true;
  if(!retry){stalled=false;openFailAt=0;cfg=null;recs=[];sig='';buf='';d=null;say('')}
  const now=new Date();
  try{await ask('MC',Math.floor(now/1000)-now.getTimezoneOffset()*60);await readCfg();if(ep===epoch)openFailAt=0}
  catch(e){if(ep===epoch){openFailAt=performance.now();if(on)say('メーターの設定を読めませんでした: '+e.message+'。')}}
  finally{if(ep===epoch)opening=false}
}
function close(t){disarm();on=false;stalled=false;opening=false;epoch++;d=null;cdi=null;say(t||'');status();draw()}
async function readCfg(){const f=await ask('MG');cfg={1:+f[3],2:+f[4],3:+f[5],4:+f[6],5:+f[7],6:+f[8],7:+f[9],8:+f[10],9:+f[11],11:+f[13],12:+f[14],13:+f[15]};if(+f[12])say('メーターの保存データが壊れていたので、オドと設定が最初の値に戻っています。');draw()}
async function readRuns(){const n=d.nrun,o=[];try{for(let i=0;i<n;i++){const f=await ask('MR',i);o.push({id:+f[3],min:+f[4],a:+f[5],b:+f[6]})}recs=o}catch{sig=''}list()}
async function act(p){say('');try{await p()}catch(e){say(e.message+'。')}}
const km=v=>(Math.floor(v/10)).toLocaleString('en')+'.'+v%10,sec=m=>(m/1000).toFixed(2);
const hm=m=>Math.floor(m/60)+'時間'+m%60+'分';
const moving=()=>d&&d.v>0;
function status(){
  $('odo').textContent=d?km(d.odo):'--';$('trip').textContent=d?km(d.trip):'--';$('avg').textContent=d&&d.avg||'--';$('tm').textContent=d?hm(d.tm):'--';
  if(d){const b=d.trb!==undefined;$('tb').hidden=$('tib').hidden=!b;if(b){$('tripb').textContent=km(d.trb);$('avgb').textContent=d.avb||'--';$('tmb').textContent=hm(d.tmb)}}else{$('tripb').textContent=$('avgb').textContent=$('tmb').textContent='--'}   // Bを送ってこない古いメーターでは、Bを出さない（古いメーターにBの命令を送るとAが消えるため）
  $('left').textContent=d&&d.v>=0?d.left:'--';$('peak').textContent=d&&d.peak?d.peak.toLocaleString('en')+' 回転':'--';
  $('runs').textContent=!d?'--':d.v<0?'0-100 速度センサーなし':d.st===1?'0-100 準備OK':d.st===2?'0-100 計測中 '+(d.ms/1000).toFixed(1)+' s':d.v>0?'0-100 停止待ち':'0-100 準備中';
  const lk=!on||!cfg||!d,mv=moving();
  if(lk||mv)disarm();
  for(const b of root.querySelectorAll('button,input'))b.disabled=lk||(mv&&!b.closest('[data-k=lay],[data-k=dim]'))||b.dataset.off==='1';
  $('run').hidden=!mv;$('lock').textContent='';
  if(cfg&&d&&(cfg[1]!==d.lay||cfg[2]!==d.dim)){cfg[1]=d.lay;cfg[2]=d.dim;drawBtns()}
}
function cdiView(){
  const live=cdi&&performance.now()-cdiAt<1500;$('cdi').hidden=!live;$('cst').hidden=live;
  $('cst').textContent=on?'CDIの報告が届いていません。':'CDIの報告を待っています。';if(!live)return;
  const fl=Object.keys(FAULT).filter(k=>(cdi.fault&~(32|256))&k).map(k=>FAULT[k]);
  const r=[['状態',cdi.fault&256?'停止入力中':STATE[cdi.st]||'?'],['回転数',cdi.rpm.toLocaleString('en')+' 回転'],['点火時期','上死点前 '+(cdi.adv/10).toFixed(1)+'度'],['使用中のカーブ','ABC'[cdi.slot]||'?'],['コンデンサ',cdi.cap+' V'],['電池',(cdi.bat/1000).toFixed(1)+' V'],['読み落とし',cdi.miss+' 回'],['ノイズ',cdi.noise+' 回'],['異常',fl.length?fl.join('、'):'なし']];
  const h=r.map(([a,b])=>`<dt>${a}</dt><dd${a==='異常'&&fl.length?' style="color:var(--red)"':''}>${b}</dd>`).join('');if(h!==shown)$('cdi').innerHTML=shown=h;
}
function list(){
  const best=Math.min(...recs.map(r=>r.b));
  $('list').innerHTML=recs.map(r=>{const t=new Date(r.min*60000);return`<li class="${r.b===best?'best':''}"><span class="s">${r.min?`${t.getUTCMonth()+1}/${t.getUTCDate()} ${t.getUTCHours()}:${String(t.getUTCMinutes()).padStart(2,'0')}`:'日時なし'}<br>0-60 ${sec(r.a)} s</span><b class="n">${sec(r.b)} s</b><button data-id="${r.id}" aria-label="0-100、${sec(r.b)}秒${r.b===best?'、一番速い記録':''}を消す">消す</button></li>`}).join('');
  for(const b of $('list').querySelectorAll('button'))twice(b,()=>ask('MX',b.dataset.id));
  $('clear').hidden=recs.length<2;status()}
function drawBtns(){for(const[k,i]of[['lay',1],['dim',2]])for(const b of $(k).children)b.setAttribute('aria-pressed',!!cfg&&cfg[i]===+b.dataset.v)}
function drawSet(){
  if(cfg)$('set').innerHTML=SET.map(([k,n,u,,lo,hi,f])=>{const v=cfg[k],[L,H]=lim(k,[k,n,u,0,lo,hi,f]);return`<div class="st"><button data-s="${k}" data-d="-1" data-off="${v<=L?1:0}" aria-label="${n}を下げる">−</button><button type="button" class="ed" data-e="${k}" aria-label="${n}、${f?(v/10).toFixed(1):v}${u}。押すと数字を入れる"><span>${n}</span><output class="n">${f?(v/10).toFixed(1):v}<br><small class="s">${u}</small></output></button><button data-s="${k}" data-d="1" data-off="${v>=H?1:0}" aria-label="${n}を上げる">＋</button></div>`}).join('');
  status()}
function draw(){drawBtns();drawSet()}
// 消す、0に戻すボタンは全部これ: 1回目で赤い「もう一度押す」に変わり、3秒（オドは5秒）以内の2回目で動く。触れた弾みの二度押し（0.4秒以内）は数えない。ほかのボタンを押すと、先の方は取り消し
// chk: 1回目に押した時の検査。falseなら何もしない。undo: 取り消した時の後始末
function twice(b,fn,fin='',chk=()=>true,undo=()=>{},ms=3000){const t=b.querySelector('i')||b,lab=t.textContent,r=b.dataset.r,c=r&&b.querySelector('span'),cap=c&&c.textContent;   // data-r = ふだんは出さず、1回目に押した時だけ名前の所に出す、することの名前
  let h=0,dt=0,at=0,done=0,busy=0;
  const name=()=>{t.textContent=busy?'送信中…':h?'もう一度押す':done?fin:lab;if(c)c.textContent=h?r:cap};
  const off=()=>{clearTimeout(h);h=0;delete b.dataset.h;if(disarm===off)disarm=()=>{};name();undo()};
  b.onclick=()=>{if(busy)return;const now=performance.now();
    if(!h){if(chk()===false)return;disarm();disarm=off;clearTimeout(dt);at=now;done=0;b.dataset.h=1;h=setTimeout(off,ms);name();return}
    if(now-at<400)return;
    clearTimeout(h);h=0;delete b.dataset.h;if(disarm===off)disarm=()=>{};undo();busy=1;name();
    act(async()=>{try{await fn();if(!fin)return;done=1;dt=setTimeout(()=>{done=0;name()},2000)}finally{busy=0;name()}})}}
twice($('ta'),()=>ask('MT'),'戻しました');twice($('tb'),()=>ask('MT',1),'戻しました');twice($('fuel'),()=>ask('MF'),'戻しました');
twice($('preset'),()=>ask('MP'),'消しました');twice($('clear'),()=>ask('MX',0));
for(const[k,i]of[['lay',1],['dim',2]])$(k).onclick=e=>{const b=e.target.closest('button');if(b)act(async()=>{await ask('MS',i,b.dataset.v);cfg[i]=+b.dataset.v;drawBtns()})};
$('set').onclick=e=>{const b=e.target.closest('button');if(!b||b.dataset.x)return;if(b.dataset.e){edit(b);return}
  if(!b.dataset.s)return;const k=+b.dataset.s,d0=+b.dataset.d,q=SET.find(x=>x[0]===k);
  sq=sq.then(async()=>{if(!on||!cfg||!d||moving())return;const[lo,hi]=lim(k,q),v=Math.max(lo,Math.min(hi,cfg[k]+q[3]*d0));if(v===cfg[k])return;
    await act(async()=>{await ask('MS',k,v);cfg[k]=v;const f=document.activeElement===b;drawSet();if(f){const nb=$('set').querySelector(`[data-s="${k}"][data-d="${d0}"]`);if(nb&&!nb.disabled)nb.focus()}})}).catch(()=>{})};
// 数字を押すと、その場で数字を入れられる。左右を「やめる」「決定」にし、iOSの決定キーがないキーボードでも確定できる
function edit(b){const k=+b.dataset.e;if($('set').querySelector('form')){drawSet();b=$('set').querySelector(`[data-e="${k}"]`);if(!b)return}
  const q=SET.find(x=>x[0]===k),z=q[6]?10:1,[lo,hi]=lim(k,q),row=b.closest('.st');
  const cancel=document.createElement('button'),ok=document.createElement('button'),fm=document.createElement('form'),h=document.createElement('span'),i=document.createElement('input');
  cancel.type='button';cancel.dataset.x='0';cancel.textContent='やめる';cancel.setAttribute('aria-label',`${q[1]}の入力をやめる`);
  ok.type='button';ok.dataset.x='1';ok.className='ok';ok.textContent='決定';ok.setAttribute('aria-label',`${q[1]}を決定`);
  i.inputMode=q[6]?'decimal':'numeric';i.autocomplete='off';i.placeholder=(cfg[k]/z).toFixed(q[6]);i.setAttribute('aria-label',`${q[1]}（${q[2]}）`);h.textContent=q[1];fm.append(h,i);row.replaceChildren(cancel,fm,ok);i.focus();let end=0;
  const fin=go=>{if(end)return;end=1;if(!go){i.blur();drawSet();return}
    const t=i.value.normalize('NFKC').replace(/,/g,'').trim(),re=q[6]?/^\d+(\.\d)?$/:/^\d+$/,v=Math.round(parseFloat(t)*z);
    if(!t){i.blur();drawSet();return}
    if(!re.test(t)||v<lo||v>hi){i.blur();say(`${q[1]}は、${lo/z}〜${hi/z}${q[2]}${q[6]?'（小数1桁まで）':'（整数）'}で入れてください。`);drawSet();return}
    i.blur();sq=sq.then(()=>act(async()=>{try{await ask('MS',k,v);cfg[k]=v}finally{drawSet()}})).catch(()=>{})};
  fm.onsubmit=e=>{e.preventDefault();fin(true)};
  cancel.onpointerdown=ok.onpointerdown=e=>e.preventDefault();
  cancel.onclick=()=>fin(false);ok.onclick=()=>fin(true)}
// オドは取り返しがつかないので、前と後の数字を見せて2回押し（5秒）。書き直したら取り消し
const ODO='オド（km）';let odoV=null;
$('odof').onsubmit=e=>{e.preventDefault();$('odogo').click()};$('odoi').oninput=()=>disarm();
twice($('odogo'),async()=>{await ask('MS',10,odoV);$('odoi').value=''},'合わせました',()=>{if(!d)return false;const t=$('odoi').value.normalize('NFKC').replace(/,/g,'').trim();if(!/^\d{1,6}(\.\d)?$/.test(t)){say('オドは数字で入れてください（例: 25437.8）。');return false}
  odoV=Math.round(parseFloat(t)*10);if(odoV>9999999){say('オドは999,999.9kmまでです。');return false}
  say('');$('odoi').blur();$('odol').textContent=`${km(d.odo)} → ${km(odoV)} km`},()=>{$('odol').textContent=ODO},5000);
setInterval(()=>{if(on&&d&&performance.now()-lastAt>2000){d=null;stalled=true;say('メーターからの報告が止まりました。');status()}cdiView()},250);
draw();
return{feed,open,close};
}
