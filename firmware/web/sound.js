// 試運転ページだけの、2スト単気筒の作り物の音。音源ファイルは使わない。メーター本体には入らない。
// 爆発1回分の圧力の波を1回転に1回並べ（高さ = 回転数/60 Hz）、高さが変わっても動かない共鳴（チャンバーとサイレンサーの代わり）に通す。
function NS1Sound(ctx){
  'use strict';
  const REF=6000,N=64,L=Math.round(ctx.sampleRate*60/REF);        // 6000回転で録った64回転分を、速さを変えて回す
  let seed=7;const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;
  // rough: 不揃いさ。アクセルを閉じると2ストは毎回は燃えない
  const wave=rough=>{const b=ctx.createBuffer(1,N*L,ctx.sampleRate),d=b.getChannelData(0),n=N*L;let prev=1;
    for(let c=0;c<N;c++){
      let a=1-rough*rnd();if(rough>.3&&rnd()<.38)a=prev<.5?1.15:.22;prev=a;
      const at=c*L+Math.round((rnd()-.5)*rough*L*.05);let hiss=0;
      for(let i=0;i<L*1.4;i++){const x=i/L;
        hiss+=(rnd()*2-1-hiss)*.45;
        const y=a*(Math.exp(-x/.032)*(1-Math.exp(-x/.003))*1.9-Math.exp(-(((x-.24)/.09)**2))*.55+Math.exp(-(((x-.47)/.06)**2))*.28+hiss*Math.exp(-x/.13)*.5);   // 排気、チャンバーの吸い出し、戻ってくる波、ガスの音
        d[((at+i)%n+n)%n]+=y}}
    let m=0;for(const v of d)m+=v;m/=n;for(let i=0;i<n;i++)d[i]-=m;return b};
  const node=(t,o={})=>{const f=ctx.createBiquadFilter();f.type=t;for(const k in o)f[k].value=o[k];return f},gain=v=>{const g=ctx.createGain();g.gain.value=v;return g};
  const src=[wave(.12),wave(.55)].map(b=>{const s=ctx.createBufferSource();s.buffer=b;s.loop=true;s.start();return s}),on=gain(0),off=gain(1),drive=gain(1);
  src[0].connect(on).connect(drive);src[1].connect(off).connect(drive);
  const sh=ctx.createWaveShaper(),cv=new Float32Array(1025);for(let i=0;i<1025;i++)cv[i]=Math.tanh((i/512-1)*2.2);sh.curve=cv;sh.oversample='2x';
  const pipe=node('peaking',{frequency:520,Q:1.3,gain:7}),pipe2=node('peaking',{frequency:1250,Q:1.6,gain:9}),bark=node('peaking',{frequency:2600,Q:1.1,gain:0}),lp=node('lowpass',{frequency:1800,Q:.5}),hp=node('highpass',{frequency:150,Q:.6}),vol=gain(0),out=gain(0),lim=ctx.createDynamicsCompressor();
  lim.threshold.value=-9;lim.ratio.value=8;lim.attack.value=.004;lim.release.value=.12;
  drive.connect(sh).connect(pipe).connect(pipe2).connect(bark).connect(lp).connect(hp).connect(vol).connect(lim).connect(out).connect(ctx.destination);
  const step=(a,b,x)=>{x=Math.min(1,Math.max(0,(x-a)/(b-a)));return x*x*(3-2*x)};
  let load=.3,last=null;
  return{
    // rpm: 回転数、open: アクセル0〜1
    set(rpm,open,t=ctx.currentTime){
      load+=(open-load)*(last===null?1:Math.min(1,(t-last)*14));last=t;
      const band=step(7600,9600,rpm)*load,k=(p,v,c=.02)=>p.setTargetAtTime(v,t,c);       // band: パワーバンドに乗った具合
      for(const s of src)k(s.playbackRate,Math.max(.02,rpm/REF),.012);
      const clean=Math.max(step(.05,.45,load),.65*step(3000,6000,rpm))*step(1500,4200,rpm);   // 開けている時と高回転は毎回きれいに燃える
      k(on.gain,clean);k(off.gain,1-clean);
      k(drive.gain,.4+.35*load+.45*band);
      k(bark.gain,4+9*band);k(bark.frequency,2100+rpm*.08);
      k(lp.frequency,1500+2200*load+rpm*.12+4000*band);
      k(vol.gain,rpm<250?0:(.2+.12*load+.06*band)*(1.6-.6*step(1000,5000,rpm)));
    },
    fade(v,c=.05){out.gain.setTargetAtTime(v,ctx.currentTime,c)},
  };
}
