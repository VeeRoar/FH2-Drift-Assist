/* The mock occupies the normal chase update slot and exercises the same
   inner callback that FH2 runs after its normal or Extra Options spring. */
static float mock_yaw, drawn_yaw, mock_spring_offset;
static void mock_chase(void *raw,float dt,unsigned char cut) {
    (void)dt;(void)cut;
    unsigned char *camera=raw;
    putf(camera+0x1c0,mock_yaw);
    putf(camera+0x1c4,0.375f);
    FH2Context ctx={0};
    ctx.rbx=(uintptr_t)camera;
    chase_spin_heading(&ctx,NULL);
    memcpy(&drawn_yaw,camera+0x1c0,sizeof(drawn_yaw));
    /* A six-metre chase orbit, in the coordinate convention FH2 uses when
       composing the rendered pose. chase_update then applies its real pivot. */
    const float look[]={-cosf(drawn_yaw),0.0f,-sinf(drawn_yaw)};
    const double eye[]={-6.0*look[0],2.5,-6.0*look[2]};
    memcpy(camera+0x1b0,look,sizeof(look));
    memcpy(camera+0x190,eye,sizeof(eye));
}

static void chase_test_frame(unsigned char *camera,int index,float body_yaw,int cut) {
    putf(body-0x360,-cosf(body_yaw));
    putf(body-0x358,-sinf(body_yaw));
    mock_yaw=spin_camera_wrap(body_yaw+mock_spring_offset);
    chase_update(camera,1.0f/60,(unsigned char)cut,index);
    float spring=0,rate=0;
    memcpy(&spring,camera+0x1c0,sizeof(spring));
    memcpy(&rate,camera+0x1c4,sizeof(rate));
    assert(spring==mock_yaw && rate==0.375f);
}

static void check_aligned_spring_rebound(unsigned char *camera) {
    /* Challenge the handover with a damped native heading that briefly
       swings past centre after the car completes the rotation. */
    putf(body-0x350,-18.0f);putf(body-0x348,0);
    const float rad=0.01745329252f;
    for(int sign=-1;sign<=1;sign+=2) {
        chase_test_frame(camera,0,0,1);
        chase_test_frame(camera,0,0,0);
        for(int step=1;step<=144;step++) chase_test_frame(camera,0,sign*step*6.2831853f/144,0);
        float native_peak=0, drawn_peak=0, drawn_opposite=0;
        for(int frame=1;frame<=240;frame++) {
            float t=frame/60.0f;
            mock_spring_offset=sign*22.0f*rad*expf(-3.0f*t)*sinf(1.4f*6.2831853f*t);
            chase_test_frame(camera,0,0,0);
            native_peak=fmaxf(native_peak,fabsf(mock_spring_offset));
            drawn_peak=fmaxf(drawn_peak,fabsf(drawn_yaw));
            drawn_opposite=fmaxf(drawn_opposite,-sign*drawn_yaw);
        }
        printf("FH2 aligned-spin spring disturbance: input peak %.2f deg, "
               "rendered peak %.2f deg, opposite excursion %.2f deg\n",
               native_peak/rad,drawn_peak/rad,drawn_opposite/rad);
        assert(drawn_peak<=native_peak+0.01f && fabsf(drawn_yaw)<0.001f);
        mock_spring_offset=0;
    }
}

/* A full rotation ending with a 24-degree sideslip makes the handover visible.
   The stock-spring fixture looks toward the nose and the held view faces travel. */
static void check_chase_recovery_time(unsigned char *camera) {
    const float travel=24.0f*0.01745329252f;
    putf(body-0x350,-18.0f*cosf(travel));putf(body-0x348,-18.0f*sinf(travel));
    for(int direction=-1;direction<=1;direction+=2) {
        chase_test_frame(camera,0,0,1);
        chase_test_frame(camera,0,0,0);
        for(int step=1;step<=144;step++)
            chase_test_frame(camera,0,direction*step*6.2831853f/144,0);
        assert(spin_views[0].state.holding);
        int delay=0,visible=0,settled=0;
        float last_hold=drawn_yaw;
        double last_eye[3];
        memcpy(last_eye,camera+0x190,sizeof(last_eye));
        float last_look=drawn_yaw, last_step=0, max_step=0,max_eye_step=0, max_kick=0;
        for(int frame=1;frame<=360;frame++) {
            chase_test_frame(camera,0,0,0);
            if(spin_views[0].state.holding) last_hold=drawn_yaw;
            else if(!delay) delay=frame;
            if(delay && !visible && fabsf(drawn_yaw-last_hold)>0.01745329252f) visible=frame;
            if(visible && !settled && fabsf(drawn_yaw)<travel*0.05f) settled=frame;
            double eye[3];
            float look[3];
            memcpy(eye,camera+0x190,sizeof(eye));
            memcpy(look,camera+0x1b0,sizeof(look));
            float yaw=atan2f(-look[2],-look[0]);
            float step=spin_camera_wrap(yaw-last_look);
            float eye_step=(float)hypot(eye[0]-last_eye[0],eye[2]-last_eye[2]);
            max_step=fmaxf(max_step,fabsf(step));
            max_eye_step=fmaxf(max_eye_step,eye_step);
            max_kick=fmaxf(max_kick,fabsf(step-last_step));
            assert(isfinite(eye_step) && eye_step<0.34f);
            memcpy(last_eye,eye,sizeof(last_eye));
            last_look=yaw;last_step=step;
        }
        assert(delay>0 && visible>=delay && settled>=visible);
        printf("FH2 simulated %s 360, 18 m/s, 2.4 s, exit angle 24 deg: "
               "hold ends %.3f s, first 1 deg %.3f s, 95%% aligned %.3f s after spin\n",
               direction>0?"CW":"CCW",delay/60.0,visible/60.0,settled/60.0);
        printf("FH2 mock orbit with native forward pivot: exit peak eye %.2f cm/frame, "
               "look %.2f deg/frame, largest rate change %.2f deg/s per frame\n",
               100.0*max_eye_step,57.29578*max_step,57.29578*max_kick*60.0);
    }
    putf(body-0x350,-20);putf(body-0x348,0);
}

static void check_chase_spin(void) {
    unsigned char camera[0x300]={0}, other_camera[0x300]={0}, target[0x4c00]={0};
    unsigned char basis[48], velocity[16];
    memcpy(basis,body-0x380,sizeof(basis));
    memcpy(velocity,body-0x350,sizeof(velocity));
    putp(camera+8,target);
    putp(other_camera+8,target);
    putp(target,base+0x2c5ce28);
    putp(target+0x4be8,body);
    putf(body-0x350,-20);putf(body-0x348,0);
    for(int i=0;i<3;i++) original_chase[i]=mock_chase;
    assert(camera_enabled && stabilize_spins);
    for (int index=0;index<3;index++) {
        /* Some input devices advertise an orbit axis while centered. */
        camera[0x208]=1;
        chase_test_frame(camera,index,0,1);
        chase_test_frame(camera,index,0,0);
        for (int step=1;step<=120;step++) {
            chase_test_frame(camera,index,step*6.2831853f/120,0);
            if (step==60) assert(fabsf(drawn_yaw)<0.8f);
        }
        for(int step=0;step<90;step++) chase_test_frame(camera,index,0,0);
        assert(fabsf(drawn_yaw)<0.0001f && !spin_views[index].state.holding);
    }
    check_chase_recovery_time(camera);
    check_aligned_spring_rebound(camera);
    for (int pass=0;pass<7;pass++) {
        chase_test_frame(camera,0,0,1);
        chase_test_frame(camera,0,0,0);
        for (int step=1;step<=55;step++) chase_test_frame(camera,0,-step*0.05236f,0);
        assert(fabsf(drawn_yaw)<0.9f && spin_views[0].state.holding);
        if (pass==0) camera[0x218]=1;
        if (pass==1) putf(camera+0x20c,0.6f);
        if (pass==2) changed(NULL,"StabilizeSpins",0);
        if (pass==3) changed(NULL,"ChaseCamera",0);
        if (pass==4) {camera[0x208]=1;putf(camera+0x224,-0.6f);}
        chase_test_frame(pass==5?other_camera:camera,0,-2.93f,pass==6);
        assert(drawn_yaw==mock_yaw && !spin_views[0].state.holding);
        camera[0x208]=camera[0x218]=0;putf(camera+0x20c,0);putf(camera+0x224,0);
        changed(NULL,"StabilizeSpins",1);changed(NULL,"ChaseCamera",1);
    }
    for(int i=0;i<3;i++) original_chase[i]=NULL;
    memcpy(body-0x380,basis,sizeof(basis));
    memcpy(body-0x350,velocity,sizeof(velocity));
}
