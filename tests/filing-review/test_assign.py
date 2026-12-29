#!/usr/bin/env python3
"""Exercise real output interfaces with synthetic scores and snapshots, never private text."""
import copy
import csv
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from urllib.parse import quote

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'filing-review'))
import assign

TOPICS={'alpha':'g-p-a','beta':'g-p-b','locked':'g-p-ro','unmapped':None}
POLICY={'schema':1,'kind':'synthetic','workspace':'fixture-workspace','topics':TOPICS}
# Deliberately fixed test double for infer --planes stdout; not a learned classifier.
STUB='''#!/usr/bin/env python3
import sys
from pathlib import Path
assert len(sys.argv)==6 and sys.argv[1]=='--planes' and sys.argv[5]=='1'
t=Path(sys.argv[4]).read_text()
if t=='fail':sys.exit(1)
for k in ('alpha','beta','locked','unmapped'):
 print(k, '0.8' if k==t else '-0.5', int(k==t), sep='\\t')
'''
def passage(cid,node,text,assistant='a'):
    s='sha256:'+'a'*64+'#conversation='+quote(cid,safe='')+'&user='+quote(node,safe='')+'&assistant='+quote(assistant,safe='')
    rid=hashlib.sha256(json.dumps([cid,node,assistant],ensure_ascii=False).encode()).hexdigest()
    return dict(zip(assign.PASSAGES,[rid,cid,s,'2026-01-01','held-out',text,'synthetic reply']))

def fixture():
    data=[]
    cases={'clear':['alpha','alpha','neutral'], 'mixed':['alpha','beta'], 'weak':['alpha','neutral'],
           'unscoreable':['alpha','alpha','fail'], 'already':['alpha','alpha'], 'missing':['alpha','alpha'],
           'readonly':['locked','locked'],'unmapped':['unmapped','unmapped'],'branch':['alpha']}
    for cid,texts in cases.items():
        for i,t in enumerate(texts): data.append(passage(cid,'u'+str(i),t))
    data.append(passage('branch','u0','alpha','alternate'))
    return data

class TestReview(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir=tempfile.TemporaryDirectory(); cls.root=Path(cls.dir.name)
        d=cls.root; cls.passages=fixture()
        cls.snapshot=assign.load(os.environ['FILING_FIXTURE_SNAPSHOT'])
        cls.path=d/'passages.tsv'
        with cls.path.open('w',newline='') as f:
            w=csv.DictWriter(f,fieldnames=assign.PASSAGES,delimiter='\t');w.writeheader();w.writerows(cls.passages)
        cls.model=d/'model'; cls.model.write_bytes(b'synthetic encoder stand-in')
        cls.planes=d/'user-corrected.planes'; cls.planes.write_bytes(b'synthetic planes stand-in')
        cls.infer=d/'infer';cls.infer.write_text(STUB);cls.infer.chmod(0o700)
        (d/'COMPLETE').touch()
        with (d/'inputs.tsv').open('w') as f:
            f.write('key\tvalue\nsource_kind\tsynthetic\npassages_sha256\t'+'f'*64+'\ndense_model_sha256\t'+assign.sha(cls.model)+'\nuser-corrected.planes_sha256\t'+assign.sha(cls.planes)+'\n')
        cls.score,cls.evidence=assign.native_scorer(cls.path,d,cls.model,cls.infer,assign.sha(cls.infer),'corrected','synthetic',TOPICS)
        # Avoid descriptor binding (function stored on class).
        cls.score=staticmethod(cls.score)
        cls.ledger=assign.plan(cls.passages,cls.score,cls.evidence,cls.snapshot,POLICY)
        cls.by=assign.keyed(cls.ledger,'thread_id')
        if os.environ.get('FILING_FIXTURE_INITIAL'):
            Path(os.environ['FILING_FIXTURE_INITIAL']).write_text(''.join(json.dumps(x,sort_keys=True)+'\n' for x in cls.ledger))
    @classmethod
    def tearDownClass(cls):cls.dir.cleanup()
    def test_ledger(self):
        expected={'clear':('proposed_review',[]),'already':('already_filed',[]),
                  'mixed':('abstain',['mixed_topics']),'weak':('abstain',['insufficient_turn_support']),
                  'unscoreable':('abstain',['unscoreable_turn']),'missing':('abstain',['thread_identity_unverified']),
                  'readonly':('abstain',['destination_read_only']),'unmapped':('abstain',['unmapped_topic']),
                  'branch':('abstain',['insufficient_turn_support'])}
        self.assertEqual({k:(v['state'],v['reasons']) for k,v in self.by.items()},expected)
        self.assertEqual(self.by['clear']['destination_project_id'],'g-p-a')
        self.assertEqual(self.by['branch']['total_turns'],1)
        self.assertTrue(all(not r['execute'] for r in self.ledger))
        self.assertNotIn('synthetic reply',json.dumps(self.ledger))
    def test_corrections(self):
        def corr(k,dest,action='choose'):
            return {'thread_id':k,'prior_assignment_sha256':self.by[k]['assignment_sha256'],'action':action,'destination_project_id':dest,'reason':'fixture review'}
        edits=[corr('mixed','g-p-b'),corr('clear',None,'reject')]
        result=assign.keyed(assign.replay(self.ledger,edits,self.snapshot),'thread_id')
        self.assertEqual(result['mixed']['state'],'human_reviewed_proposal')
        self.assertEqual(result['clear']['state'],'human_rejected')
        self.assertNotEqual(result['mixed']['assignment_sha256'],self.by['mixed']['assignment_sha256'])
        self.assertFalse(result['mixed']['execute'])
        for edit in (corr('missing','g-p-a'),corr('mixed','g-p-ro'),corr('mixed','g-p-unknown')):
            with self.assertRaises(ValueError):assign.replay(self.ledger,[edit],self.snapshot)
        with self.assertRaises(ValueError):assign.replay(self.ledger,[edits[0],edits[0]],self.snapshot)
        changed=copy.deepcopy(self.snapshot);changed['projects'][0]['name']='renamed'
        with self.assertRaises(ValueError):assign.replay(self.ledger,edits,changed)
        if os.environ.get('FILING_FIXTURE_LEDGER'):
            Path(os.environ['FILING_FIXTURE_LEDGER']).write_text(''.join(json.dumps(x,sort_keys=True)+'\n' for x in result.values()))
    def test_provenance(self):
        bad=copy.deepcopy(self.passages);bad[0]['conversation']='wrong'
        with self.assertRaises(ValueError):assign.plan(bad,self.score,self.evidence,self.snapshot,POLICY)
        bad=copy.deepcopy(self.passages);bad[-1]['user']='conflicting alternate branch'
        with self.assertRaises(ValueError):assign.plan(bad,self.score,self.evidence,self.snapshot,POLICY)
        bad=copy.deepcopy(self.snapshot);bad['workspace']='other'
        with self.assertRaises(ValueError):assign.plan(self.passages,self.score,self.evidence,bad,POLICY)
        bad=copy.deepcopy(self.snapshot);bad['complete']=False
        with self.assertRaises(ValueError):assign.plan(self.passages,self.score,self.evidence,bad,POLICY)
        with self.assertRaises(ValueError):assign.native_scorer(self.path,self.root,self.model,self.infer,'0'*64,'corrected','synthetic',TOPICS)
        with self.assertRaises(ValueError):assign.native_scorer(self.path,self.root,self.model,self.infer,assign.sha(self.infer),'corrected','private',TOPICS)
    def test_repeat(self):
        self.assertEqual(self.ledger,assign.plan(self.passages,self.score,self.evidence,self.snapshot,POLICY))

if __name__=='__main__':unittest.main(verbosity=2)
