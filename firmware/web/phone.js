// メーターのスマホ画面。つなぎ方は知らない: 送る関数をもらい、届いた文字をfeed()で受け取る。
// 試運転ページでは中のプログラムと、phone.htmlではBluetoothとつなぐ。
function NS1Phone(root,send){
'use strict';
const css=`
.ph{--bg:light-dark(#ecebe6,#101112);--card:light-dark(#fff,#1b1d1f);--ink:light-dark(#17181a,#f1f0ec);--sub:light-dark(#5a5c60,#a9abae);--line:light-dark(#cfcec8,#34373a);--hot:light-dark(#d63f08,#e84a10);--sel:light-dark(#f6d9cb,#40261a);--red:light-dark(#b3180f,#ff6b5e);--good:light-dark(#157a3a,#4cc77a);
background:var(--bg);color:var(--ink);font:18px/1.45 "Hiragino Sans","Noto Sans JP",system-ui,sans-serif;display:grid;gap:12px;align-content:start}
.ph *{box-sizing:border-box;min-width:0}.ph [hidden]{display:none!important}
.ph section{background:var(--card);border-radius:16px;padding:16px;display:grid;gap:12px}
.ph h2{font-size:18px;line-height:1.2;margin:0}.ph p{margin:0}.ph .s{font-size:15px;color:var(--sub)}
.ph .n{font-variant-numeric:tabular-nums;font-weight:700}
.ph button{font:inherit;font-weight:700;color:inherit;min-height:64px;padding:8px 14px;border:2px solid var(--line);border-radius:14px;background:var(--card);cursor:pointer;touch-action:manipulation;user-select:none;-webkit-user-select:none}
.ph button:active:not(:disabled){background:var(--sel);border-color:var(--hot)}
.ph button:disabled{opacity:.45;cursor:default}.ph button[aria-pressed=true]{background:var(--hot);border-color:var(--hot);color:#fff}
.ph :focus-visible{outline:3px solid var(--hot);outline-offset:2px}
.ph .seg{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:10px}.ph .seg button{padding:8px 4px}
.ph .two{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.ph .big{font-size:34px;line-height:1.1;white-space:nowrap}.ph .row{display:flex;justify-content:space-between;align-items:center;gap:12px}
.ph ol{list-style:none;margin:0;padding:0;display:grid}.ph li{display:grid;grid-template-columns:1fr auto 64px;gap:12px;align-items:center;padding:6px 0;border-top:1px solid var(--line)}
.ph li b{font-size:24px}.ph li button{min-height:52px;padding:4px;font-size:15px}.ph .best b{color:var(--good)}
.ph dl{display:grid;grid-template-columns:auto 1fr;gap:6px 16px;margin:0}.ph dt{color:var(--sub)}.ph dd{margin:0;text-align:right;font-weight:700;font-variant-numeric:tabular-nums}
.ph details>div{display:grid;gap:14px;margin-top:14px}.ph summary{font-weight:700;min-height:44px;display:flex;align-items:center;cursor:pointer}
.ph summary::after{content:"開く";margin-left:auto;color:var(--sub);font-weight:400;font-size:15px}.ph details[open] summary::after{content:"閉じる"}
.ph .st{display:grid;grid-template-columns:1fr 64px 92px 64px;gap:8px;align-items:center}.ph .st output{text-align:center}
.ph input{font:inherit;color:inherit;background:var(--bg);border:2px solid var(--line);border-radius:14px;min-height:64px;padding:8px 12px;width:100%}
.ph .tr{display:grid;justify-items:center;align-content:center;gap:1px;padding:4px 6px;line-height:1.2}.ph .tr span,.ph .tr i{font-size:14px;font-style:normal;font-weight:400;color:var(--sub)}.ph .tr b{font-size:24px;line-height:1.1;white-space:nowrap}.ph .tr small{font-size:14px;margin-left:3px}.ph .tr i{font-weight:700;color:inherit}.ph .tr[data-h],.ph .tr[data-h]:active{background:var(--red);border-color:var(--red);color:light-dark(#fff,#1b0502)}.ph .tr[data-h] span{color:inherit}
.ph .msg{padding:12px 14px;border-radius:14px;background:var(--sel);outline:2px solid var(--red)}
@media(max-width:480px){.ph .st{grid-template-columns:64px 1fr 64px}.ph .st>:first-child{grid-column:1/-1}.ph .big{font-size:28px}}`;
const FAULT={128:'コンデンサの電圧が高すぎて昇圧を止めた',1024:'サイリスタが切れず充電できない',1:'走行中にピックアップの信号が切れた',16:'12Vが低いので点火を止めている',8:'使用中のカーブが壊れて見本に替わった',4:'保存データが壊れていた',64:'割り込みが遅れて点火を1回やめた',2:'点火の基準がノイズで乱れた',512:'後から来るパルス(D7)が来ていない',256:'停止入力が入っている',32:'電源が切れずに再起動した'};
const STATE=['停止','同期待ち','始動','運転中','ピックアップの信号切れ'];
const ERR={1:'命令の形が違う',3:'入れられる範囲の外',5:'走行中は変えられない',11:'メーターが知らない命令'};
// 番号, 名前, 単位, 刻み, 下限, 上限, 小数
const SET=[[3,'シフト表示の始まり','回転',100,1000,11800,0],[4,'シフト表示の点滅','回転',100,2200,13000,0],[5,'水温の警告','℃',1,80,118,0],[6,'電圧が低い警告','V',1,90,130,1],[7,'電圧が高い警告','V',1,140,159,1],[9,'車輪1回転のパルス数','個',1,0,36,0],[8,'車輪1回転の距離','mm',5,1000,2500,0],[13,'満タンで走る距離','km',5,30,400,0],[11,'前スプロケット','丁',1,10,20,0],[12,'後ろスプロケット','丁',1,30,55,0]];
root.classList.add('ph');
root.innerHTML=`<style>${css}</style>
<div class="msg" role="alert" data-k="msg" hidden></div>
<p data-k="run" hidden>走行中なので、変えられるのは表示と明るさだけです。</p>
<section><div data-k="odob"><p class="s">オド</p><p class="n big"><span data-k="odo">--</span><small> km</small></p></div>
<div class="two" data-k="trips"><button class="tr" data-k="ta"><span>トリップA</span><b class="n"><em data-k="trip" style="font-style:normal">--</em><small>km</small></b><i></i></button><button class="tr" data-k="tb" hidden><span>トリップB</span><b class="n"><em data-k="tripb" style="font-style:normal">--</em><small>km</small></b><i></i></button></div>
<div class="two" data-k="tinfo"><div><p class="s">Aの平均速度と走行時間</p><p class="n"><b data-k="avg">--</b> km/h<br><b data-k="tm">--</b></p></div><div data-k="tib" hidden><p class="s">Bの平均速度と走行時間</p><p class="n"><b data-k="avgb">--</b> km/h<br><b data-k="tmb">--</b></p></div></div></section>
<section><h2>給油</h2><p>あと <b class="n" data-k="left">--</b> km くらい</p><button data-k="fuel">満タンにした</button><p class="s" data-k="fn" hidden>トリップAも一緒に0に戻ります。</p></section>
<section><h2>0-100km/h</h2><p data-k="runs" role="status">--</p><ol data-k="list"></ol><button data-k="clear" hidden>記録を全部消す</button></section>
<section><h2>CDI</h2><p data-k="cst" class="s">CDIの報告を待っています。</p><dl data-k="cdi" hidden></dl></section>
<section><h2>メーターの表示</h2><div class="two" data-k="lay"><button data-v="1">標準</button><button data-v="3">スポーツ</button><button data-v="0">数字一覧</button><button data-v="2">CDI</button></div>
<h2>明るさ</h2><div class="seg" data-k="dim"><button data-v="0">自動</button><button data-v="1">昼</button><button data-v="2">夜</button></div>
<div class="row"><p>最高回転 <b class="n" data-k="peak">--</b></p><button data-k="preset">消す</button></div></section>
<section><details><summary>設定</summary><div><p class="s" data-k="lock"></p><div data-k="set" style="display:grid;gap:12px"></div>
<form data-k="odof" style="display:grid;gap:8px"><label for="ns1odo">オドを純正の距離に合わせる（km）</label><div style="display:grid;grid-template-columns:1fr auto;gap:10px"><input id="ns1odo" data-k="odoi" inputmode="decimal" autocomplete="off"><button>合わせる</button></div></form></div></details></section>`;
const $=k=>root.querySelector(`[data-k="${k}"]`);
const crc=s=>{let c=0xFFFF;for(let j=0;j<s.length;j++){c^=s.charCodeAt(j)<<8;for(let i=0;i<8;i++)c=c&0x8000?(c<<1^0x1021)&0xFFFF:c<<1&0xFFFF}return c.toString(16).toUpperCase().padStart(4,'0')};
let on=false,d=null,cfg=null,recs=[],cdi=null,cdiAt=0,lastAt=0,sig='',buf='',rid=0,epoch=0,shown='';
const wait=new Map();let chain=Promise.resolve();
const say=t=>{$('msg').textContent=t;$('msg').hidden=!t};
function ask(cmd,...a){                              // 返事が来るまで次を送らない。来なければ同じものを送り直す
  const ep=epoch,run=async()=>{for(let k=0;k<3;k++){
    if(ep!==epoch||!on)throw Error('接続が切れた');
    const id=String(rid=rid%65000+1),s=[cmd,id,...a].join(','),p=new Promise(r=>{wait.set(id,r);setTimeout(()=>{if(wait.delete(id))r(null)},1200)});
    await send('$'+s+'*'+crc(s)+'\n');const f=await p;
    if(f){if(f[0]==='ME')throw Error(ERR[f[2]]||'理由'+f[2]);return f}}
    throw Error('メーターから返事がない')};
  const r=chain.then(run);chain=r.catch(()=>{});return r}
function feed(t){buf+=t;let i;while((i=buf.indexOf('\n'))>=0){const m=/\$([^$*]*)\*([0-9A-F]{4})\r?$/.exec(buf.slice(0,i));buf=buf.slice(i+1);if(m&&crc(m[1])===m[2])got(m[1].split(','))}if(buf.length>4000)buf=''}
function got(f){
  if(f[0]==='MD'){const n=f.slice(2).map(Number);d={v:n[0],odo:n[1],trip:n[2],peak:n[3],st:n[4],ms:n[5],nrun:n[6],top:n[7],lay:n[8],dim:n[9],clk:n[10],avg:n[11],tm:n[12],left:n[13],trb:n[15],avb:n[16],tmb:n[17]};lastAt=performance.now();status();const k=d.nrun+'/'+d.top;if(cfg&&k!==sig){sig=k;readRuns()}return}
  if(f[0]==='T'){cdi={rpm:+f[2],adv:+f[3],slot:+f[4],st:+f[5],fault:parseInt(f[6],16),bat:+f[7],cap:+f[8],miss:+f[9],noise:+f[10]};cdiAt=performance.now();return}
  if(f[0][0]!=='M')return;
  const w=wait.get(f[1]);if(w){wait.delete(f[1]);w(f)}
}
async function open(){                              // つながった直後に呼ぶ
  epoch++;on=true;cfg=null;recs=[];sig='';buf='';d=null;say('');
  const now=new Date();
  try{await ask('MC',Math.floor(now/1000)-now.getTimezoneOffset()*60);await readCfg()}catch(e){if(on)say('メーターの設定を読めませんでした: '+e.message+'。')}
}
function close(t){on=false;epoch++;d=null;cdi=null;say(t||'');status();draw()}
async function readCfg(){const f=await ask('MG');cfg={1:+f[3],2:+f[4],3:+f[5],4:+f[6],5:+f[7],6:+f[8],7:+f[9],8:+f[10],9:+f[11],11:+f[13],12:+f[14],13:+f[15]};if(+f[12])say('メーターの保存データが壊れていたので、オドと設定が最初の値に戻っています。');draw()}
async function readRuns(){const n=d.nrun,o=[];try{for(let i=0;i<n;i++){const f=await ask('MR',i);o.push({id:+f[3],min:+f[4],a:+f[5],b:+f[6]})}recs=o}catch{sig=''}list()}
async function act(p){say('');try{await p()}catch(e){say(e.message+'。')}}
const km=v=>(Math.floor(v/10)).toLocaleString('en')+'.'+v%10,sec=m=>(m/1000).toFixed(2);
const hm=m=>Math.floor(m/60)+'時間'+m%60+'分';
const moving=()=>d&&d.v>0;
const names=[];                                     // トリップのボタンの下の言葉を書き直す関数
function status(){
  $('odo').textContent=d?km(d.odo):'--';$('trip').textContent=d?km(d.trip):'--';$('avg').textContent=d&&d.avg||'--';$('tm').textContent=d?hm(d.tm):'--';
  if(d){const b=d.trb!==undefined;$('tb').hidden=$('tib').hidden=$('fn').hidden=!b;if(b){$('tripb').textContent=km(d.trb);$('avgb').textContent=d.avb||'--';$('tmb').textContent=hm(d.tmb)}}else{$('tripb').textContent=$('avgb').textContent=$('tmb').textContent='--'}   // Bを送ってこない古いメーターでは、Bを出さない（古いメーターにBの命令を送るとAが消えるため）。給油と連動するのも、Bを送ってくるメーターから
  for(const f of names)f();
  $('left').textContent=d&&d.v>=0?d.left:'--';$('peak').textContent=d&&d.peak?d.peak+' 回転':'--';
  $('runs').textContent=!d?'--':d.v<0?'速度のセンサーが付くと計れます。':d.st===1?'準備OK。発進すると自動で計ります。':d.st===2?'計測中 '+(d.ms/1000).toFixed(1)+' 秒':d.v>0?'一度止まると、次の発進から計れます。':'もう少しで準備できます。';
  const lk=!on||!cfg||!d,mv=moving();
  for(const b of root.querySelectorAll('button,input'))b.disabled=lk||(mv&&!b.closest('[data-k=lay],[data-k=dim]')&&b!==$('preset'))||b.dataset.off==='1';
  $('run').hidden=!mv;$('lock').textContent=mv?'走行中は変えられません。止まると変えられます。':'';
  if(cfg&&d&&(cfg[1]!==d.lay||cfg[2]!==d.dim)){cfg[1]=d.lay;cfg[2]=d.dim;draw()}
}
function cdiView(){
  const live=cdi&&performance.now()-cdiAt<1500;$('cdi').hidden=!live;$('cst').hidden=live;
  $('cst').textContent=on?'CDIの報告が届いていません。':'CDIの報告を待っています。';if(!live)return;
  const fl=Object.keys(FAULT).filter(k=>cdi.fault&k).map(k=>FAULT[k]);
  const r=[['状態',STATE[cdi.st]||'?'],['回転数',cdi.rpm+' 回転'],['点火時期','上死点前 '+(cdi.adv/10).toFixed(1)+'度'],['使用中のカーブ','ABC'[cdi.slot]||'?'],['コンデンサ',cdi.cap+' V'],['電池',(cdi.bat/1000).toFixed(1)+' V'],['読み落とし',cdi.miss+' 回'],['ノイズ',cdi.noise+' 回'],['異常',fl.length?fl.join('、'):'なし']];
  const h=r.map(([a,b])=>`<dt>${a}</dt><dd${a==='異常'&&fl.length?' style="color:var(--red)"':''}>${b}</dd>`).join('');if(h!==shown)$('cdi').innerHTML=shown=h;
}
function list(){
  const best=Math.min(...recs.map(r=>r.b));
  $('list').innerHTML=recs.map(r=>{const t=new Date(r.min*60000);return`<li class="${r.b===best?'best':''}"><span class="s">${r.min?`${t.getUTCMonth()+1}/${t.getUTCDate()} ${t.getUTCHours()}:${String(t.getUTCMinutes()).padStart(2,'0')}`:'日時なし'}${r.b===best?' 一番速い':''}<br>0-60は ${sec(r.a)}秒</span><b class="n">${sec(r.b)}秒</b><button data-id="${r.id}" aria-label="${sec(r.b)}秒の記録を消す">消す</button></li>`}).join('');
  $('clear').hidden=recs.length<2;status()}
function draw(){
  for(const[k,i]of[['lay',1],['dim',2]])for(const b of $(k).children)b.setAttribute('aria-pressed',!!cfg&&cfg[i]===+b.dataset.v);
  if(cfg)$('set').innerHTML=SET.map(([k,n,u,,lo,hi,f])=>{const v=cfg[k],L=k===4?Math.max(lo,cfg[3]+1200):lo,H=k===3?cfg[4]-1200:hi;return`<div class="st"><span>${n}</span><button data-s="${k}" data-d="-1" data-off="${v<=L?1:0}" aria-label="${n}を下げる">−</button><output class="n">${f?(v/10).toFixed(1):v}<br><small class="s">${u}</small></output><button data-s="${k}" data-d="1" data-off="${v>=H?1:0}" aria-label="${n}を上げる">＋</button></div>`}).join('');
  status()}
function twice(b,t,fn){let h=0;const lab=b.textContent;b.onclick=()=>{if(h){clearTimeout(h);h=0;b.textContent=lab;act(fn)}else{b.textContent=t;h=setTimeout(()=>{h=0;b.textContent=lab},3000)}}}
// トリップのボタン: 1回目で「もう一度押す」に変わり、3秒以内の2回目で0に戻る。触れた弾みの二度押し（0.4秒以内）は数えない。もう片方を押すと、先の方は取り消し。Aは給油までの距離も一緒に戻るので、そう書く
const calm=[];
for(const[k,...a]of[['ta'],['tb',1]]){const b=$(k),t=b.querySelector('i'),fuel=()=>k==='ta'&&!$('tb').hidden,lab=()=>fuel()?'0に戻す（給油も）':'0に戻す';let h=0,at=0,done=0;
  const off=()=>{clearTimeout(h);h=0;delete b.dataset.h;name()};const name=()=>{const s=h?fuel()?'もう一度（給油も）':'もう一度押す':done?'戻しました':lab();if(t.textContent!==s)t.textContent=s};calm.push(off);names.push(name);name();
  b.onclick=()=>{const now=performance.now();if(!h){for(const f of calm)f();at=now;b.dataset.h=1;h=setTimeout(off,3000);name();return}if(now-at<400)return;
    off();act(async()=>{await ask('MT',...a);done=1;name();setTimeout(()=>{done=0;name()},2000)})}}
twice($('fuel'),'もう一度押すと満タンに戻ります',()=>ask('MF'));
twice($('clear'),'もう一度押すと全部消えます',()=>ask('MX',0));
$('preset').onclick=()=>act(()=>ask('MP'));
$('list').onclick=e=>{const b=e.target.closest('button');if(!b)return;if(b.dataset.h)act(()=>ask('MX',b.dataset.id));else{b.dataset.h=1;b.textContent='本当に消す';setTimeout(()=>{delete b.dataset.h;b.textContent='消す'},3000)}};
for(const[k,i]of[['lay',1],['dim',2]])$(k).onclick=e=>{const b=e.target.closest('button');if(b)act(async()=>{await ask('MS',i,b.dataset.v);cfg[i]=+b.dataset.v;draw()})};
$('set').onclick=e=>{const b=e.target.closest('button');if(!b)return;const k=+b.dataset.s,q=SET.find(x=>x[0]===k),v=Math.max(q[4],Math.min(q[5],cfg[k]+q[3]*b.dataset.d));act(async()=>{await ask('MS',k,v);cfg[k]=v;const f=document.activeElement===b;draw();if(f)$('set').querySelector(`[data-s="${k}"][data-d="${b.dataset.d}"]`).focus()})};
$('odof').onsubmit=e=>{e.preventDefault();const t=$('odoi').value.normalize('NFKC').replace(/,/g,'').trim(),v=Math.round(parseFloat(t)*10);if(!/^\d{1,6}(\.\d*)?$/.test(t)){say('オドは数字で入れてください（例: 25437.8）。');return}act(async()=>{await ask('MS',10,v);$('odoi').value='';$('odoi').blur()})};
setInterval(()=>{if(on&&d&&performance.now()-lastAt>2000){d=null;say('メーターからの報告が止まりました。');status()}cdiView()},250);
draw();
return{feed,open,close};
}
