#!/usr/bin/env node
// Register through the existing authoritative workspace API, never edit state.json.
// Explicit trust and a closed workspace are required. No forced lock takeover.
import fs from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
import {createHash,randomUUID} from 'node:crypto';
const here=path.dirname(fileURLToPath(import.meta.url));
const sha=async p=>createHash('sha256').update(await fs.readFile(p)).digest('hex');
const require=(ok,msg)=>{if(!ok)throw Error(msg)};
const NET='04cf2b4ed1da5af054bbba92d559b43d41be8fdbc174b63a4bdaaec140a465c2';
const [profilePath,workspace,trust]=process.argv.slice(2);
require(profilePath&&workspace&&trust==='--trust'&&process.argv.length===5,'Usage: node register.mjs PROFILE_JSON WORKSPACE --trust');
require(process.versions.node.startsWith('24.'),'Node 24 required');
const p=JSON.parse(await fs.readFile(profilePath,'utf8'));
require(p.schema===1&&p.label==='NNUE A'&&p.module_id==='org.chesslab.experimental.e3.nnueprobe'&&p.module_version==='1.0.0'&&p.abi_major===2&&Object.keys(p.configuration).length===0&&p.network_sha256===NET&&p.qs_pruning.see===false&&p.qs_pruning.delta===false,'Unexpected NNUE A profile');
const c=p.config;
const sameOptions=(a,b)=>Object.keys(a??{}).length===Object.keys(b??{}).length&&Object.entries(b??{}).every(([k,v])=>a?.[k]===v);
require(c.kind==='chesslab'&&path.isAbsolute(c.path)&&c.args.length===1&&path.isAbsolute(c.args[0])&&c.options.NumericTT==='true'&&c.options.MultiPV==='1'&&c.options.Hash==='16','Unexpected engine config');
const entries=Object.entries(p.artifacts);require(entries.length===3&&p.artifacts[c.path]===c.sha256&&entries.some(([f,h])=>path.basename(f)==='nn-04cf2b4ed1da.nnue'&&h===NET)&&typeof p.artifacts[c.args[0]]==='string','Incomplete artifacts');
for(const [f,h] of entries){require(path.isAbsolute(f)&&/^[a-f0-9]{64}$/.test(h)&&await sha(f)===h,'Artifact identity mismatch: '+f)}
const {Workspace}=await import(pathToFileURL(path.resolve(here,'../../controller/dist/workspace/service.js')).href);
const w=await Workspace.open(path.resolve(workspace));
let result;
try {
    const existing=Object.values(w.snapshot().profiles).filter(x=>x.label===p.label);
    if(existing.length){
        require(existing.length===1&&existing[0].config.path===c.path&&existing[0].config.sha256===c.sha256&&JSON.stringify(existing[0].config.args)===JSON.stringify(c.args)&&sameOptions(existing[0].config.options,c.options)&&existing[0].artifacts?.[c.args[0]]===p.artifacts[c.args[0]],'NNUE A name already registered with a different identity; use the GUI to review or replace it explicitly');
        result={status:'already_registered',id:existing[0].id,profile:existing[0]};
    }else{
        const ack=await w.dispatch({version:1,commandId:randomUUID(),operation:'engine.register',payload:{label:p.label,trust:true,config:c},expectedRevision:w.snapshot().revision});
        require(ack.accepted,'Registration rejected: '+JSON.stringify(ack));
        const saved=w.snapshot().profiles[ack.result.id];require(saved&&saved.label===p.label&&saved.config.sha256===c.sha256&&saved.artifacts?.[c.args[0]]===p.artifacts[c.args[0]]&&Array.isArray(saved.identity.m2)&&saved.identity.m2.some(line=>line.includes('artifact_sha256 '+p.artifacts[c.args[0]]))&&saved.identity.m2.some(line=>line.includes('score_units centipawns abi 2')),'Registry identity mismatch');
        result={status:'registered',id:ack.result.id,profile:saved};
    }
}finally{await w.close()}
console.log(JSON.stringify(result,null,2));
