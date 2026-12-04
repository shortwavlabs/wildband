#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Stephane P. Pericat
"""PANIC acknowledgements under concurrency (docs/p1/PANIC-FIX.md): an explicit state machine of the plug-in's PANIC path,
explored exhaustively over every interleaving of the audio thread, the message-thread timer and the editor.

It models, step by step, what src/Plugin.cpp, src/ReceiverControl.h and src/Radio.cpp do: processBlock publishing CC 120
and RECEIVE toggles and hushing the radio; the timer pass (receiverLock, take(), applyTo(), cancelLocked(), unhush(),
connect); the editor's panic(); and Radio::read() (generations, the 20 ms fade as a ramp of two steps, the switch to a
new station only once the old one has faded, the hush). The receiver thread is assumed to deliver a station at once
(the worst case for PANIC), except in the read that
flushes the old one: the receiver pushes nothing new before that flush. A message thread that stalls is an interleaving in which the timer simply does not run.

Safety: whenever the radio is heard, the station heard was granted by a gesture made after every hush so far.
Liveness: after the scripts, with the timer and the audio thread running, no hush is left unanswered, and a station
granted after the last PANIC is heard.

    python3 -I tools/panic_interleavings.py          exit 0 if the protocol named "bound" holds in every scenario
                                                     and the protocol of b2a7668 shows the counterexample (the control)
"""
import sys

PROTOCOLS = {
    # b2a7668: processBlock hushes, then publishes; the timer counts the hushes after take() and acknowledges them only
    # on a pass that applies a PANIC; the hush ends when acknowledged and the gain has reached zero.
    'b2a7668': dict(cc120=('hush', 'pub_panic', 'read'),
                    timer=('lock_take', 'apply', 'count_if_panic', 'cancel_if_panic', 'unhush_if_panic', 'connect_unlock'),
                    editor=('e_hush', 'e_count', 'e_revoke_locked', 'e_unhush'),
                    hard_cut=False),
    # bound: processBlock publishes, then hushes; the timer counts the hushes under its lock BEFORE take() (every MIDI
    # hush so counted has its PANIC published, so this take or an earlier one consumed it and revoked) and acknowledges
    # that count on every pass; the editor's panic() runs under the same lock; the hush ends on acknowledgement, with a
    # hard cut of whatever the reader was fading.
    'bound': dict(cc120=('pub_panic', 'hush', 'read'),
                  timer=('lock_count', 'take', 'apply', 'cancel_if_panic', 'unhush', 'connect_unlock'),
                  editor=('e_lock', 'e_hush', 'e_count', 'e_revoke', 'e_unhush_unlock'),
                  hard_cut=True),
}

PLAYING = dict(rcv=True, rgrant=0, conn=True, gen=1, url=True, ggrant=0, rgen=1, rdgrant=0, gain=2, playing=True)
GRANTED_IDLE = dict(rcv=True, rgrant=0, conn=False, gen=0, url=False, ggrant=-1, rgen=0, rdgrant=-1, gain=0, playing=False)
OFF = dict(rcv=False, rgrant=-1, conn=False, gen=0, url=False, ggrant=-1, rgen=0, rdgrant=-1, gain=0, playing=False)
R = ('read',) * 5      # enough reads, with no timer pass among them, for a fade, the switch and a new station: a stalled message thread
SCENARIOS = [
    ('review hypothesis: PANIC, a later toggle, a newer PANIC; three timer passes', PLAYING, ('cc120', 'toggle', 'cc120') + R, 3, False),
    ('CC 120 while RECEIVE was just granted and the receiver idle', GRANTED_IDLE, ('cc120',) + R, 2, False),
    ('a toggle, then CC 120, with the editor PANIC in between', PLAYING, ('toggle', 'cc120') + R, 2, True),
    ('PANIC, then a later toggle that must be heard', PLAYING, ('cc120', 'toggle') + R, 2, False),
    ('CC 120 with RECEIVE off', OFF, ('cc120',) + R, 2, False),
    ('the editor PANIC while a timer pass runs, the radio playing', PLAYING, R, 1, True),
]


def initial(radio):
    s = dict(seq=0, lasthush=-1, hushes=0, released=0, quiet=0, wp=False, wt=0, wtt=-1, we=0,
             pa=0, pt=0, pe=0, abe=0, lock='', th=0, tp=False, tt=0, ttt=-1, en=0)
    s.update(radio)
    return s


def request(s, url, grant):
    s['gen'] += 1
    s['url'] = url
    s['ggrant'] = grant if url else -1


def read(s, proto):
    """One Radio::read(): returns (heard, station grant), or raises on a safety violation."""
    g = s['gen']
    switched = False
    if s['rgen'] != g:
        s['playing'] = False
        if s['gain'] == 0:                                   # the old station has faded: drop it, take the new one
            s['rgen'], s['rdgrant'], switched = g, s['ggrant'], True
    if s['rgen'] == g and s['url'] and not s['playing'] and not switched:
        s['playing'] = True                                  # buffered at once (the worst case), but not in the read that flushed the ring
    before = s['gain']
    target = 2 if s['playing'] else 0
    s['gain'] = min(target, before + 1) if target > before else max(target, before - 1)
    raw = max(before, s['gain']) > 0
    h = s['hushes']
    hushed = h != s['quiet']
    if hushed and s['released'] >= h:
        if PROTOCOLS[proto]['hard_cut']:
            s['quiet'], s['gain'], s['playing'] = h, 0, False
        elif s['gain'] == 0:
            s['quiet'] = h
    heard = raw and not hushed
    if heard and s['rdgrant'] <= s['lasthush']:
        raise AssertionError('heard a station granted at %d after a hush at %d' % (s['rdgrant'], s['lasthush']))
    return heard


def hush(s):
    s['hushes'] += 1
    s['seq'] += 1
    s['lasthush'] = s['seq']


def stop(s):
    if s['conn']:
        request(s, False, -1)
        s['conn'] = False


def step(s, who, op, proto):
    """Applies one atomic step; returns False if it may not run now (the lock)."""
    if op in ('lock_take', 'lock_count', 'e_lock', 'e_revoke_locked') and s['lock'] not in ('', who):
        return False
    if who == 'a':
        if op == 'hush': hush(s)
        elif op == 'pub_panic': s['wp'], s['wt'], s['wtt'] = True, 0, -1            # a PANIC discards every pending toggle
        elif op == 'begin': s['abe'] = s['we']
        elif op == 'pub_toggle':
            if s['abe'] == s['we']:                                                 # not superseded since the block began
                s['seq'] += 1
                s['wt'], s['wtt'] = s['wt'] ^ 1, s['seq']
        elif op == 'read': read(s, proto)
    elif who == 't':
        if op == 'lock_take':
            s['lock'] = 't'
            s['tp'], s['tt'], s['ttt'] = s['wp'], s['wt'], s['wtt']
            s['wp'], s['wt'] = False, 0
        elif op == 'lock_count': s['lock'], s['th'] = 't', s['hushes']
        elif op == 'take':
            s['tp'], s['tt'], s['ttt'] = s['wp'], s['wt'], s['wtt']
            s['wp'], s['wt'] = False, 0
        elif op == 'apply':
            if s['tp']: s['rcv'] = False
            if s['tt']:
                s['rcv'] = not s['rcv']
                if s['rcv']: s['rgrant'] = s['ttt']
        elif op == 'count_if_panic':
            if s['tp']: s['th'] = s['hushes']
        elif op == 'cancel_if_panic':
            if s['tp']: stop(s)
        elif op == 'unhush_if_panic':
            if s['tp']: s['released'] = max(s['released'], s['th'])
        elif op == 'unhush': s['released'] = max(s['released'], s['th'])
        elif op == 'connect_unlock':
            if s['rcv'] and not s['conn']:
                request(s, True, s['rgrant'])
                s['conn'] = True
            elif not s['rcv']:
                stop(s)
            s['lock'] = ''
    else:
        if op == 'e_lock': s['lock'] = 'e'
        elif op == 'e_hush': hush(s)
        elif op == 'e_count': s['en'] = s['hushes']
        elif op in ('e_revoke', 'e_revoke_locked'):
            s['we'] += 1                                                            # discardToggles: a new epoch; a PANIC stays
            s['wt'] = 0
            s['rcv'] = False
            stop(s)
        elif op == 'e_unhush': s['released'] = max(s['released'], s['en'])
        elif op == 'e_unhush_unlock':
            s['released'] = max(s['released'], s['en'])
            s['lock'] = ''
    return True


def programs(proto, blocks, passes, editor):
    p = PROTOCOLS[proto]
    audio = []
    for b in blocks:
        audio += list(p['cc120']) if b == 'cc120' else ['begin', 'pub_toggle', 'read'] if b == 'toggle' else ['read']
    return dict(a=audio, t=list(p['timer']) * passes, e=list(p['editor']) if editor else [])


def finish(s, proto):
    """The scripts are done: the timer and the audio thread run on. Liveness is judged at the end."""
    heard = False
    for _ in range(4):
        for op in PROTOCOLS[proto]['timer']:
            step(s, 't', op, proto)
        for _ in range(4):
            heard = read(s, proto)
    if s['hushes'] != s['quiet']:
        raise AssertionError('a hush is never answered')
    if s['rcv'] and not heard:
        raise AssertionError('RECEIVE is on after the last PANIC, but nothing is heard')


def explore(proto, radio, blocks, passes, editor):
    progs = programs(proto, blocks, passes, editor)
    pc = dict(a='pa', t='pt', e='pe')
    seen, ends = set(), 0
    stack = [(initial(radio), [])]
    while stack:
        s, trace = stack.pop()
        key = tuple(sorted(s.items()))
        if key in seen:
            continue
        seen.add(key)
        moved = False
        for who in 'ate':
            if s[pc[who]] >= len(progs[who]):
                continue
            n = dict(s)
            op = progs[who][s[pc[who]]]
            try:
                if not step(n, who, op, proto):
                    continue
            except AssertionError as e:
                return False, len(seen), ends, trace + [who + ':' + op], str(e)
            n[pc[who]] += 1
            moved = True
            stack.append((n, trace + [who + ':' + op]))
        if not moved:
            ends += 1
            try:
                finish(dict(s), proto)
            except AssertionError as e:
                return False, len(seen), ends, trace + ['(then the timer and the audio thread run on)'], str(e)
    return True, len(seen), ends, None, None


def main():
    names = dict(a='audio', t='timer', e='editor')
    ok = True
    for proto in PROTOCOLS:
        print('protocol %s' % proto)
        for name, radio, blocks, passes, editor in SCENARIOS:
            held, states, ends, trace, why = explore(proto, radio, blocks, passes, editor)
            print('  %s  %s: %d states, %d complete interleavings%s' % ('holds' if held else 'FAILS', name, states, ends, '' if held else ': ' + why))
            if not held:
                print('      counterexample: ' + ', '.join('%s %s' % (names[t.split(':')[0]], t.split(':')[1]) if ':' in t else t for t in trace))
            if proto == 'bound':
                ok = ok and held
            elif name.startswith('review hypothesis'):
                ok = ok and not held                                                # the control: the model must find it
    print('result: %s' % ('the bound protocol holds everywhere, and the model finds the counterexample in b2a7668' if ok else 'NOT as required'))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
