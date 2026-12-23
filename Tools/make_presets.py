"""Pretvara factory_presets.txt u FactoryPresets.cpp. Nivoi (output_gain) dolaze iz factory_trims.txt."""
import re, os
here = os.path.dirname(os.path.abspath(__file__))
K = {'A':'filter_model_a','B':'filter_model_b','bl':'filter_blend','c':'filter_cutoff','r':'filter_resonance','d':'filter_drive','p':'filter_response',
 'sl':'filter_slope','rt':'filter_routing','bo':'filter_b_offset','bp':'filter_b_response','mx':'mix','fm':'fb_mode','fa':'fb_amount','ff':'fb_frequency',
 'ft':'fb_tone','fd':'fb_drive','fx':'fb_mix','fs':'fb_stereo','st':'sat_type','sd':'sat_drive','sc':'sat_character','so':'sat_tone','sm':'sat_mix',
 'sp':'spec_on','sz':'spec_size','ss':'spec_source','spos':'spec_position','sfo':'spec_focus','sre':'spec_resonance','ssh':'spec_shift','sde':'spec_deform','smx':'spec_mix',
 'w':'st_width','mb':'st_mono_below','gd':'gen_drift','gr':'gen_rate','gc':'gen_chance','ge':'gen_evolve','gt':'gen_time','gl':'gen_limit',
 'q':'seq_run','qst':'seq_steps','qv':'seq_division','qsw':'seq_swing','qg':'seq_gate','qp':'seq_probability','qh':'seq_humanize','qdi':'seq_direction',
 'qtr':'seq_transition','qti':'seq_time','qev':'seq_evolve','qk':'seq_keep',
 'la':'seq_cutoff_amount','lr':'seq_resonance_amount','ld':'seq_drive_amount','lp':'seq_response_amount','lm':'seq_morph_amount','lf':'seq_feedback_amount'}
for n in '12':
    for a, b in dict(r='rate', s='shape', g='glide', y='sync', v='division', u='unipolar', p='phase', t='stereo', d='depth').items(): K[f'l{n}{a}'] = f'lfo{n}_{b}'
GEN = ['cutoff','resonance','drive','response','morph','feedback','spec_position','width']
LANE = {'cut':'cutoff','res':'resonance','dri':'drive','rsp':'response','mor':'morph','fb':'feedback','pro':'probability','tr':'transition'}

def parse(path):
    cat = None
    for line in open(path, encoding='utf-8'):
        line = line.strip()
        if not line or line[0] == '#': continue
        if line[0] == '[': cat = line[1:-1]; continue
        name, body = [x.strip() for x in line.split('|')]
        params, lanes = {}, {}
        for tok in body.split():
            if tok.startswith('lsp'): continue
            if m := re.fullmatch(r'm(\d)=(\d)>(\d+):(-?[\d.]+)(?::(\d))?', tok):
                i = m[1]; params |= {f'mod{i}_source': m[2], f'mod{i}_dest': m[3], f'mod{i}_amount': m[4]}
                if m[5]: params[f'mod{i}_scale'] = m[5]
            elif tok.startswith('gon'):
                on = {int(x) for x in tok[3:].split(',')}
                for i, g in enumerate(GEN): params[f'gen_{g}'] = str(int(i in on))
            elif '=' in tok:
                k, v = tok.split('='); lane = LANE[k]; vals = v.split(',')
                if lane == 'probability': lanes['probability'] = [str(round(int(x) / 9, 3)) for x in vals]
                elif lane == 'transition': lanes['transition'] = vals
                else:
                    lanes[lane] = [str(round((0 if x == '-' else int(x)) / 9, 3)) for x in vals]
                    if '-' in vals: lanes['active'] = ['0' if x == '-' else '1' for x in vals]
                    params[f'seq_{lane}_on'] = '1'
            else:
                m = re.fullmatch(r'([A-Za-z]+(?:[12][a-z])?)(-?[\d.]+)', tok)
                params[K[m[1]]] = m[2]
        if 'seq_run' in params and 'seq_cutoff_on' not in params: params['seq_cutoff_on'] = '0'
        yield cat, name, params, lanes

if __name__ == '__main__':
    trims = {}
    t = os.path.join(here, 'factory_trims.txt')
    if os.path.exists(t):
        for line in open(t, encoding='utf-8'):
            n, v = line.rstrip('\n').split('\t'); trims[n] = v
    out = ['// Generisano: Tools/make_presets.py. Mijenjaj Tools/factory_presets.txt, ne ovaj fajl.', '#include "FactoryPresets.h"', '', 'namespace fa::presets', '{',
           'const std::vector<FactoryPreset>& factoryPresets()', '{', '    static const std::vector<FactoryPreset> all {']
    for cat, name, params, lanes in parse(os.path.join(here, 'factory_presets.txt')):
        if name in trims: params['output_gain'] = trims[name]
        a = ' '.join(f'{k}={v}' for k, v in params.items()); b = ' '.join(f"{k}={','.join(v)}" for k, v in lanes.items())
        out.append(f'        {{ "{cat}", "{name}",\n          "{a}",\n          "{b}" }},')
    out += ['    };', '    return all;', '}', '}', '']
    open(os.path.join(here, '..', 'Source', 'Presets', 'FactoryPresets.cpp'), 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
