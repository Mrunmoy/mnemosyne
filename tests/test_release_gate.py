#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
import importlib.util, pathlib, unittest
path=pathlib.Path(__file__).resolve().parents[1]/'tools/release_gate.py'
spec=importlib.util.spec_from_file_location('release_gate',path);gate=importlib.util.module_from_spec(spec);spec.loader.exec_module(gate)
class ReleaseGate(unittest.TestCase):
    def setUp(self):
        self.sha='a'*40;self.repo='Mrunmoy/mnemosyne'
        self.run={'head_sha':self.sha,'head_branch':'main','event':'push','status':'completed','conclusion':'success','head_repository':{'full_name':self.repo}}
        self.pr={'merged_at':'2026-12-10','merge_commit_sha':self.sha,'base':{'ref':'main','repo':{'full_name':self.repo}}}
    def allowed(self,automatic=True):return gate.eligible(self.sha,self.sha,[self.run],[self.pr],self.repo,automatic)
    def test_exact_merge(self):self.assertTrue(self.allowed())
    def test_manual_exact_ci(self):self.assertTrue(gate.eligible(self.sha,self.sha,[self.run],[],self.repo,False))
    def test_old_ci(self):self.run['head_sha']='b'*40;self.assertFalse(self.allowed(False))
    def test_failed_ci(self):self.run['conclusion']='failure';self.assertFalse(self.allowed())
    def test_pr_ci(self):self.run['event']='pull_request';self.assertFalse(self.allowed())
    def test_fork(self):self.run['head_repository']['full_name']='other/repo';self.assertFalse(self.allowed())
    def test_related_commit_is_not_merge(self):self.pr['merge_commit_sha']='b'*40;self.assertFalse(self.allowed())
    def test_other_base(self):self.pr['base']['ref']='dev';self.assertFalse(self.allowed())
    def test_qualified_ancestor(self):self.assertTrue(gate.eligible(self.sha,'b'*40,[self.run],[self.pr],self.repo,True,True))
    def test_cancelled_ci(self):self.run['conclusion']='cancelled';self.assertFalse(self.allowed())
    def test_skipped_ci(self):self.run['conclusion']='skipped';self.assertFalse(self.allowed())
    def test_unmerged_pr(self):self.pr['merged_at']=None;self.assertFalse(self.allowed())
    def test_direct_push(self):self.assertFalse(gate.eligible(self.sha,self.sha,[self.run],[],self.repo,True))
    def test_not_main_tip(self):self.assertFalse(gate.eligible(self.sha,'b'*40,[self.run],[self.pr],self.repo,False))
if __name__=='__main__':unittest.main()
