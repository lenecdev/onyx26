package dev.onyx.bridge;









public final class HandAttackClock {
    public float attack=-1f, combo=-1f;
    private long previous=-1L, lastSwing=-1L;
    public void sample(long now,boolean swinging,float swing,boolean loop,
                       boolean attackEnabled,float attackSpeed,
                       boolean comboEnabled,float comboSpeed) {
        if(!loop) {


            previous=-1L;lastSwing=-1L;
            attack=attackEnabled?tied(swing,attackSpeed):-1f;
            combo=comboEnabled?tied(swing,comboSpeed):-1f;
            return;
        }
        float dt=previous<0?0:(now-previous)/1.0e9f;
        if(dt<0 || dt>.25f) {attack=combo=-1f;lastSwing=-1L;dt=0;}
        previous=now;
        if(swinging)lastSwing=now;


        boolean ongoing=swinging || (lastSwing>=0 && now-lastSwing<=75_000_000L);
        attack=advance(attack,dt,ongoing,attackEnabled,attackSpeed);
        combo=advance(combo,dt,ongoing,comboEnabled,comboSpeed);
    }


    private static float tied(float swing,float speed) {
        if(!Float.isFinite(swing) || !(swing>0f))return -1f;
        if(!Float.isFinite(speed))speed=1f;
        float phase=swing*Math.max(.05f,speed);
        return phase<1f?phase:-1f;
    }
    private static float advance(float phase,float dt,boolean swinging,boolean enabled,float speed) {
        if(!enabled)return -1f;
        if(phase<0)return swinging?0f:-1f;
        if(!Float.isFinite(speed))speed=1f;
        phase+=dt*Math.max(.05f,speed)/.30f;
        if(phase>=1f)return swinging?phase-(float)Math.floor(phase):-1f;
        return phase;
    }
}
