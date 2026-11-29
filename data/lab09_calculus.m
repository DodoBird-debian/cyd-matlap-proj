% Experiment 9 - symbolic and numerical calculus
clear; figure;
t=linspace(0,2,201); q=2*(1-exp(-3*t));
i=zeros(1,length(t)); dt=t(2)-t(1);
for k=2:length(t)-1
 i(k)=(q(k+1)-q(k-1))/(2*dt);
end
i(1)=6; i(end)=6*exp(-3*t(end));
plot(t,i,'c-'); grid on;
title('Current = derivative of charge'); xlabel('Time (s)'); ylabel('Current (A)');
area=0;
for k=2:length(t)
 area=area+(i(k)+i(k-1))*dt/2;
end
fprintf('Integrated current = %.4f C\n',area);
assert(abs(area-q(end))<0.002); syms x y k
f=x^4-2*x^2+5; d=diff(f); disp('Derivative'); disp(d);
assert(double(subs(d,x,1))==0);
assert(int(3*x^2+2,x,0,2)==12);
assert(abs(int(int(x+y,y,0,x),x,0,1)-0.5)<0.0001);
assert(abs(limit(sin(2*x)/x,x,0)-2)<0.0001);
assert(symsum(k^3,k,1,4)==100);
assert(abs(symsum(1/3^k,k,0,Inf)-1.5)<0.0001);
disp('Lab 09 OK');
