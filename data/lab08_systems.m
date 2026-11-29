% Experiment 8 - numerical systems and polynomial roots
clear;
R=[10 -2;-2 8]; V=[12;0]; I=R\V;
disp('Mesh currents (A)'); disp(I);
assert(max(abs(R*I-V))<0.0001);
c=[1 -5 6]; r=roots(c); disp('Roots of x^2-5x+6'); disp(r);
assert(max(abs(polyval(c,r)))<0.0001);
syms x y
p=expand((x+2)^3); disp(p);
q=simplify((x^2-9)/(x-3)); disp(q);
assert(double(subs(q,x,4))==7);
[xs,ys]=solve(x^2+y^2-25,x-y-1,x,y);
disp('Symbolic system solutions'); disp(xs); disp(ys);
assert(max(abs(xs.^2+ys.^2-25))<0.0001);
P=@(R) 100*R./(5+R).^2; disp(P([1 3 5]));
disp('Lab 08 OK');
