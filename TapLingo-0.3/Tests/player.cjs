"use strict";
const fs=require("node:fs"),path=require("node:path"),vm=require("node:vm");
const assert=require("node:assert/strict");
const src=fs.readFileSync(path.join(__dirname,"../Sources/UKPlayer.js"),"utf8");
const base="https://dictionary.cambridge.org";
const uk="/media/english/uk_pron/u/ukb/ukbea/ukbeaut001.mp3";
const us="/media/english/us_pron/b/bea/beaut/beaut01.mp3";
let cases=0;
function fixture({word="beautiful",url=base+"/dictionary/english/beautiful",title=word,sources=[uk],loading=false,fail=false}={}){
  const signals=[],played=[];
  const window={webkit:{messageHandlers:{tapVoice:{postMessage:x=>signals.push(x)}}}};
  const document={
    readyState:loading?"loading":"complete",
    addEventListener(){},
    querySelector:()=>title===null?null:{textContent:title},
    querySelectorAll:()=>sources.map(info=>({
      getAttribute:()=>info.src||info,
      closest:sel=>(sel.startsWith(".us.")&&info.us)||(sel.startsWith(".phrase")&&info.phrase)||
                   (sel.startsWith(".entry-body")&&info.other?{querySelector:()=>({textContent:info.other})}:null)
    }))
  };
  class Audio {
    constructor(url){this.url=url}
    play(){
      if(fail)return Promise.reject(Error("offline"));
      played.push(this.url);this.onplaying();this.onended();return Promise.resolve();
    }
  }
  let callback=null;
  vm.runInNewContext(src.replace("__EXPECTED_WORD__",JSON.stringify(word)),
    {window,document,Audio,location:new URL(url),URL,setInterval:f=>{callback=f;return 5},clearInterval(){}});
  cases++;
  return {signals,played,window,document,tick:()=>callback()};
}
async function run(){
  const a=fixture({sources:[us,uk]});
  assert.deepEqual(a.played,[base+uk]);
  assert.deepEqual(a.signals,["playing","ended"]);
  a.window.tapLingoReplay();
  assert.deepEqual(a.played,[base+uk,base+uk]);
  a.tick();assert.equal(a.played.length,2);
  for(const bad of [us,"https://invalid.example"+uk,"https://a@dictionary.cambridge.org"+uk,
    "http://dictionary.cambridge.org"+uk,"https://dictionary.cambridge.org:8081"+uk,uk+".exe",
    {src:uk,us:true},{src:uk,phrase:true},{src:uk,other:"beauty"}]){
    const r=fixture({sources:[bad]});assert.deepEqual(r.signals,["missing"]);assert.equal(r.played.length,0);
  }
  assert.deepEqual(fixture({word:"worked",url:base+"/dictionary/english/work"}).signals,["different"]);
  assert.deepEqual(fixture({title:"beauty"}).signals,["different"]);
  assert.deepEqual(fixture({title:null}).signals,["missing"]);
  assert.deepEqual(fixture({url:"https://invalid.example/dictionary/english/beautiful"}).played,[]);
  assert.deepEqual(fixture({sources:["http://[",uk]}).played,[base+uk]);
  const delayed=[];
  const d=fixture({loading:true,sources:delayed});
  assert.equal(d.signals.length,0);
  delayed.push(uk);d.tick();
  assert.deepEqual(d.signals,["playing","ended"]);
  const e=fixture({fail:true});await Promise.resolve();
  assert.deepEqual(e.signals,["error"]);
  console.log("Web player: "+cases+" offline fixtures passed");
}
run().catch(e=>{console.error(e);process.exitCode=1});
