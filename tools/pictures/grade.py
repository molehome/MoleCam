import sys,numpy as np,cv2
a=cv2.imread(sys.argv[1],-1).astype(np.float32)/65535*4
h,w=a.shape[:2]; s=h/1080
g=cv2.GaussianBlur(np.maximum(a-0.55,0),(0,0),26*s); a=a+g*0.55+cv2.GaussianBlur(a,(0,0),60*s)*0.06
a=a*1.15; a=(a*(2.51*a+0.03))/(a*(2.43*a+0.59)+0.14); a=np.clip(a,0,1)**(1/2.2)
yy,xx=np.mgrid[0:h,0:w]; r=np.hypot((xx-w/2)/w,(yy-h/2)/h); a*=(1-0.55*np.clip(r-0.28,0,1)**1.3*1.6)[...,None]
cv2.imwrite(sys.argv[2],np.clip(a*255+0.5,0,255).astype(np.uint8))
