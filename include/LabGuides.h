#pragma once
// Guides describe the embedded adaptations; manual coverage is audited in docs/lab-coverage.md.
struct LabGuide {
  const char *title, *objective, *expected, *parameter, *initial;
  double minimum, maximum;
  const char *before, *after;
};
inline const LabGuide Guides[] = {
    {"Matrices", "Create, index and copy 2D arrays.", "E unchanged; X(2,3)=chosen value.",
     "Replacement kWh", "26", 0, 1000,
     "clear; E=[12 15 18 14 16;20 22 25 21 24;8 9 10 11 12;30 28 32 31 29]; X=E; value=",
     "; X(2,3)=value; disp(E); disp(X); assert(E(2,3)==25); assert(X(2,3)==value);"},
    {"Statistics / power", "Compare resistor powers at a voltage.",
     "P=V^2/R; power decreases with R.", "Voltage (V)", "9", 0, 1000, "clear; V=",
     "; R=[100 220 330]; P=V^2./R; disp(P); assert(P(1)>=P(2)); assert(P(2)>=P(3)); "
     "assert(max(abs(P.*R-V^2))<max(1,V^2)*0.0001);"},
    {"RC charging", "Measure the RC time constant.", "At t=R*C, Vc is about 3.16 V.",
     "Resistance (ohm)", "1000", 1, 10000000, "clear; figure; R=",
     "; C=0.00001; tau=R*C; t=linspace(0,5*tau,160); vc=5*(1-exp(-t/tau)); vr=5-vc; "
     "plot(t,vc,'g'); hold on; plot(t,vr,'r'); grid on; title('RC charge / discharge'); "
     "xlabel('Time (s)'); ylabel('Voltage (V)'); disp(tau); "
     "assert(abs(vc(end)-5*(1-exp(-5)))<0.001);"},
    {"RLC impedance", "Change frequency and inspect current.", "Z=R+j*w*L+1/(j*w*C); Z*I=120.",
     "Frequency (Hz)", "50", 0.1, 100000, "clear; f=",
     "; w=2*pi*f; R=100; L=0.2; C=0.00005; Z=R+j*w*L+1/(j*w*C); I=120/Z; disp(Z); disp(I); "
     "disp(cos(angle(Z))); assert(abs(Z*I-120)<0.01);"},
    {"Decisions", "Use if/else to check a resistor rating.", "Print overloaded when V^2/150>0.25.",
     "Voltage (V)", "9", 0, 1000, "clear; V=",
     "; R=150; P=V^2/R; disp(P); if P>0.25; disp('Overloaded'); else; disp('Within rating'); end; "
     "assert(abs(P*R-V^2)<max(1,V^2)*0.0001);"},
    {"Loops", "Calculate resistor power in a for loop.", "All powers match the vector formula.",
     "Voltage (V)", "9", 0, 1000, "clear; V=",
     "; Rs=100:100:500; P=zeros(1,length(Rs)); for k=1:length(Rs); P(k)=V^2/Rs(k); end; disp(P); "
     "assert(max(abs(P-V^2./Rs))<0.001);"},
    {"Text and bits", "Convert a number to binary and hex.",
     "Binary conversion returns original N.", "Integer (0..255)", "93", 0, 255, "clear; N=",
     "; assert(N==floor(N)); code=dec2bin(N,8); disp(code); disp(dec2hex(N)); disp(double(code)); "
     "assert(bin2dec(code)==N);"},
    {"Linear systems", "Solve mesh currents and check residual.",
     "R*I equals applied V within tolerance.", "Source voltage (V)", "12", -1000, 1000,
     "clear; voltage=",
     "; R=[10 -2;-2 8]; V=[voltage;0]; I=R\\V; disp(I); "
     "assert(max(abs(R*I-V))<max(1,abs(voltage))*0.0001); c=[1 -5 6]; rootsFound=roots(c); "
     "disp(rootsFound); assert(max(abs(polyval(c,rootsFound)))<0.0001);"},
    {"Calculus", "Differentiate charge and integrate current.",
     "Trapezoid integral matches final charge.", "Decay rate (1/s)", "3", 0.1, 10,
     "clear; figure; rate=",
     "; t=linspace(0,2,201); q=2*(1-exp(-rate*t)); i=2*rate*exp(-rate*t); plot(t,i); grid on; "
     "title('Current from charge'); xlabel('Time (s)'); ylabel('Current (A)'); dt=t(2)-t(1); "
     "area=0; for k=2:length(t); area=area+(i(k)+i(k-1))*dt/2; end; disp(area); "
     "assert(abs(area-q(end))<0.005); syms x; disp(diff(x^4-2*x^2+5));"},
    {"Signals and FFT", "Filter noise and inspect a spectrum.", "FFT round trip error below 0.001.",
     "Signal frequency (Hz)", "5", 1, 80, "clear; figure; frequency=",
     "; Fs=256; t=(0:255)/Fs; x=sin(2*pi*frequency*t); xn=x+0.15*cos(2*pi*100*t); "
     "y=filter(ones(1,5)/5,1,xn); subplot(2,1,1); plot(t,xn,'r'); hold on; plot(t,y,'g'); "
     "title('Noisy / filtered'); grid on; subplot(2,1,2); f=(0:127)*Fs/256; spectrum=fft(x); "
     "plot(f,abs(spectrum(1:128))/128); title('Spectrum'); xlabel('Hz'); restored=ifft(spectrum); "
     "assert(max(abs(restored-x))<0.001); response=step(tf(1,[1 1]),0:0.1:2); "
     "assert(abs(response(end)-(1-exp(-2)))<0.001);"}};
