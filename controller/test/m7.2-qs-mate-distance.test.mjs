import test from 'node:test';
import assert from 'node:assert/strict';
import {parseFinalSearch} from '../dist/final-score.js';
const line=(kind,value,version=2,depth=7,move='g1h1',search=21)=>`info string chesslab final_score v${version} search ${search} depth ${depth} status cancelled bestmove ${move} score ${kind} ${value}`;
test('v2 QS mates beyond nominal depth retain exact distance and polarity',()=>{
 assert.deepEqual(parseFinalSearch(line('white_mate',11),'g1h1',64,21).score,{kind:'white_mate',distance:11});
 assert.deepEqual(parseFinalSearch(line('black_mate',8,2,7,'c6a8',30),'c6a8',64,30).score,{kind:'black_mate',distance:8});
 for(const kind of ['white_mate','black_mate']){
  for(const n of [1,7,8,11,1000000])assert.equal(parseFinalSearch(line(kind,n),'g1h1').score.distance,n);
  for(const n of ['0','-1','1.5','1e2','01','1000001','9007199254740992'])assert.throws(()=>parseFinalSearch(line(kind,n),'g1h1'));
  assert.throws(()=>parseFinalSearch(line(kind,8,1),'g1h1'));
  assert.equal(parseFinalSearch(line(kind,7,1),'g1h1').score.distance,7);
 }
 assert.throws(()=>parseFinalSearch(line('white_mate',11),'g1h2'));
 assert.throws(()=>parseFinalSearch(line('white_mate',11),'g1h1',64,22));
 assert.throws(()=>parseFinalSearch(line('white_mate',11,2,65),'g1h1'));
});
