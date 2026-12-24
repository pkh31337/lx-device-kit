# SPDX-License-Identifier: Apache-2.0
"""Check every positive request and all replies with Ruby cddl 0.12.14."""
import json
from pathlib import Path
import re
import subprocess
import tempfile

from lxwire import ROOT, decode


def main():
    examples=json.loads((ROOT/'protocol/cases.json').read_text(encoding='utf-8'))
    schema=(ROOT/'protocol/lx.cddl').read_text(encoding='utf-8')
    rules={}
    for kind in ['response','request']:
        names=re.search('^'+kind+r' = (.+)$',schema,re.M)[1].split(' / ')
        if len(names)!=(9 if kind=='response' else 8) or not all(re.fullmatch('[a-z-]+',x) for x in names):
            raise ValueError('Unexpected alternatives in '+kind)
        rules[kind]=names
    if not re.search('^message = response / request$', schema, re.M):
        raise ValueError('Unexpected root rule')
    # Choose a single declared alternative by direction, opcode and status.
    # Repeatedly asking cddl 0.12.14 to backtrack through all alternatives
    # can build very large diagnostic strings even for valid inputs.
    groups={}
    count=0
    for group in examples['groups']:
        for step in group['steps']:
            if not step['response']:
                continue
            for kind in ['response','request']:
                data=bytes.fromhex(step[kind])
                row=decode(data)
                code=row[2]
                if kind=='response':
                    if row[3]:
                        code=8  # failure, including unsupported commands
                elif (code>7 or (not code and row[1]!=1) or
                      (code==2 and not 0<row[6]<=2048)):
                    continue  # intentional negative request
                rule=rules[kind][code]
                groups.setdefault(rule, set()).add(data)
                count+=1
    with tempfile.TemporaryDirectory(prefix='lx-cddl-') as path:
        for name,bodies in groups.items():
            source=Path(path)/(name+'.cddl')
            source.write_text('example = '+name+'\n'+schema, encoding='utf-8')
            files=[]
            for index, body in enumerate(sorted(bodies)):
                file=Path(path)/('%s-%d.cbor'%(name,index))
                file.write_bytes(body)
                files.append(file)
            result=subprocess.run(['cddl', source, 'validate', *files], timeout=10,
                                  stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                                  text=True, check=False)
            if result.returncode:
                raise ValueError(name+' failed validation\n'+result.stderr)
            for line in result.stderr.splitlines():
                if not line.startswith('*** Unused rule '):
                    print(line)
    print('ok  CDDL · %d request and response bodies · %d rules'%(count,len(groups)))


if __name__=='__main__':
    main()
