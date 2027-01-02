import json,math
L=[l.split()[0] for l in open('ci/list.txt') if l.strip()]; n=min(7,len(L))
print(json.dumps([' '.join(L[i::n]) for i in range(n)]))
