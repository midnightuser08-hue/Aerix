-- Supabase → SQL Editor → выполнить один раз
create table public.licenses (
  code      text primary key,
  device_id text
);
alter table public.licenses enable row level security;  -- политик нет: таблицу из приложения не прочитать

create function public.activate(p_code text, p_device text) returns text
language plpgsql security definer set search_path = '' as $$
begin
  if coalesce(p_device, '') = '' then return 'invalid'; end if;
  update public.licenses set device_id = p_device
   where code = p_code and (device_id is null or device_id = p_device);
  if found then return 'ok'; end if;
  if exists (select 1 from public.licenses where code = p_code) then return 'used'; end if;
  return 'invalid';
end $$;
grant execute on function public.activate(text, text) to anon;

-- самопроверка: упадёт с ошибкой, если привязка работает неправильно
do $$
begin
  insert into public.licenses(code) values ('__test__');
  assert public.activate('__test__', 'A') = 'ok';
  assert public.activate('__test__', 'A') = 'ok';
  assert public.activate('__test__', 'B') = 'used';
  assert public.activate('__nope__', 'A') = 'invalid';
  delete from public.licenses where code = '__test__';
end $$;

-- новый случайный код (повторяй сколько нужно)
insert into public.licenses(code)
values ('AERIX-' || upper(substr(replace(gen_random_uuid()::text, '-', ''), 1, 12)))
returning code;

-- отвязать код от устройства:
-- update public.licenses set device_id = null where code = 'AERIX-...';
