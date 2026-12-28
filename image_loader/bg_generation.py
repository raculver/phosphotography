#
# A little script that generates an oscilloscope-like display using all my favourite numbers
#

import matplotlib.pyplot as plt
import numpy as np

phi = np.linspace(0, 4*np.pi, 174)
f1,f2,f3 = 1,7,4
y1 = np.sin(f1 * phi)
y2 = np.sin(f2 * phi)
y3 = np.sin(f3 * phi)

t1 = np.sin(f1 * phi) + np.sin(f2 * phi) + np.sin(f3 * phi) + 1
t2 = np.sin(f1 * phi) + np.sin(f2 * phi)**2 + np.sin(f3 * phi) + 7
t3 = np.sin(f1 * phi) + np.sin(f2 * phi) + np.sin(f3 * phi)**2 + 4

c174 = np.array((0.1,0.7,0.4))


f, ax = plt.subplots(1,1, figsize = (8,6))

np.random.seed(174)
x = np.random.random(174)
y = np.random.random(174)
s = np.random.random(174)
plt.scatter(x*174,y*10,linestyle="", marker = '+', color = c174*0.174, s = 174*s, linewidths = 1.74)

for o in np.linspace(1,0.174):
    plt.plot(t1+o, color = c174*(1-o)*1, linestyle="-")
    plt.plot(t2+o, color = c174*(1-o)*0.7, linestyle="-")
    plt.plot(t3+o, color = c174*(1-o)*0.4, linestyle="-")

f.set_facecolor("k")
plt.axis("off")
plt.tight_layout()

plt.show()
plt.savefig('test.png', bbox_inches='tight')

