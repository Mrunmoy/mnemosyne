#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Read-only exact-commit release eligibility; no tags, dispatches or releases."""
import json, os, re, subprocess

def eligible(revision, main_sha, runs, pulls, repository, automatic):
    if not re.fullmatch(r'[0-9a-f]{40}', revision) or revision != main_sha:
        return False
    passed = any(r.get('head_sha') == revision and r.get('head_branch') == 'main'
                 and r.get('event') == 'push' and r.get('status') == 'completed'
                 and r.get('conclusion') == 'success'
                 and r.get('head_repository', {}).get('full_name') == repository for r in runs)
    if not passed:
        return False
    return not automatic or any(p.get('merged_at') and p.get('merge_commit_sha') == revision
                                and p.get('base', {}).get('ref') == 'main'
                                and p.get('base', {}).get('repo', {}).get('full_name') == repository for p in pulls)

def main():
    repository = os.environ['GITHUB_REPOSITORY']
    revision = os.environ['REVISION']
    automatic = os.environ.get('RELEASE_EVENT') == 'workflow_run'
    def api(path):
        return json.loads(subprocess.check_output(['gh', 'api', f'repos/{repository}/{path}'], text=True))
    main_sha = api('git/ref/heads/main')['object']['sha']
    runs = api(f'actions/workflows/ci.yml/runs?head_sha={revision}&branch=main&event=push&per_page=100')['workflow_runs']
    pulls = api(f'commits/{revision}/pulls?per_page=100') if automatic else []
    if not eligible(revision, main_sha, runs, pulls, repository, automatic):
        raise SystemExit('Release denied: exact main-tip CI and merge eligibility were not established')
    with open(os.environ['GITHUB_OUTPUT'], 'a', encoding='utf-8') as output:
        output.write(f'eligible=true\nrevision={revision}\n')

if __name__ == '__main__':
    main()
