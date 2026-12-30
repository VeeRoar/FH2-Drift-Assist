/* Called in the existing player input critical section. All fields are
   inside the tire record already used by the rear slip observer. */
#include <string.h>
static int pull_layout;
static DriveFrame contact_frame(const unsigned char *body,int grounded,float mix){
    DriveFrame f={0};
    if(!pull_layout || !body || grounded!=4)return f;
    enum { start=0x11b0, stride=0x4b0, ready=0x1b1, ground=0x3a0, idx=0x3b0,
           fx=0x1bc, sr=0x1ec, sa=0x204 };
    if(!rear_slip_ready)return f;
    for(unsigned i=0;i<4;i++){
        const unsigned char *p=body+start+i*stride+ready;
        unsigned char row[idx+4-ready];
        if(!readmem(p,row,sizeof(row)))return (DriveFrame){0};
        p=row;
        unsigned id;
        memcpy(&id,p+(idx-ready),4);
        if(id!=i || p[0]!=1 || !p[ground-ready])return (DriveFrame){0};
        memcpy(&f.sr[i],p+(sr-ready),4);
        memcpy(&f.sa[i],p+(sa-ready),4);
        memcpy(&f.fx[i],p+(fx-ready),4);
    }
    f.valid=1;f.mix=mix;return f;
}
